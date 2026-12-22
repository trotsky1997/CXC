package CppgmTestPlatform;

use strict;
use warnings;
use Cwd qw(getcwd abs_path);
use Fcntl qw(LOCK_EX O_CREAT O_EXCL O_WRONLY);
use File::Basename qw(dirname);
use File::Spec;
use File::Temp ();

my %prepared_headers;

sub prepare_header_fixtures
{
	my ($base) = @_;
	my $sidecar = "$base.header-fixtures";
	return { args => [], reason => '' } if !-f $sidecar;
	my $key = abs_path($sidecar);
	return $prepared_headers{$key} if exists $prepared_headers{$key};
	my $result = { args => [], reason => '' };
	if ($^O =~ /^(?:MSWin32|msys|cygwin)$/i)
	{
		$result->{reason} = 'literal backslash header-name fixture requires a filesystem with backslash in one filename; native Windows uses a separator';
		$prepared_headers{$key} = $result;
		return $result;
	}

	open(my $input, '<', $sidecar) or die "Cannot read $sidecar: $!\n";
	my (@entries, %names);
	while (my $line = <$input>)
	{
		$line =~ s/\r?\n\z//;
		next if $line =~ /^\s*(?:#|$)/;
		my ($source, $name, @extra) = split(/\t/, $line, -1);
		die "$sidecar: expected a portable payload ID and one written header name\n"
			if !defined($name) || @extra;
		die "$sidecar: invalid portable payload ID\n"
			if $source !~ m{\A[A-Za-z0-9_.-]+(?:/[A-Za-z0-9_.-]+)*\z}
			|| grep { $_ eq '.' || $_ eq '..' } split(m{/}, $source);
		die "$sidecar: expected one literal-backslash filename\n"
			if $name !~ /\A[A-Za-z0-9_.\\-]+\z/ || $name !~ /\\/
			|| $name eq '.' || $name eq '..';
		die "$sidecar: duplicate written header name $name\n" if $names{$name}++;
		my $source_path = File::Spec->catfile(dirname($key), split(m{/}, $source));
		my $resolved = abs_path($source_path);
		my $parent = dirname($key) . '/';
		die "$sidecar: missing or indirect fixture payload $source\n"
			if !defined($resolved) || !-f $resolved || -l $source_path
			|| index($resolved, $parent) != 0;
		push @entries, [$resolved, $name];
	}
	close($input) or die "Cannot close $sidecar: $!\n";
	die "$sidecar: no header fixtures\n" if !@entries;
	my $directory = File::Temp::tempdir('cppgm-headers-XXXXXX', TMPDIR => 1, CLEANUP => 1);
	my $probe_name = 'literal' . chr(92) . 'backslash.h';
	my $probe = File::Spec->catfile($directory, $probe_name);
	if (!sysopen(my $probe_file, $probe, O_WRONLY | O_CREAT | O_EXCL))
	{
		$result->{reason} = "literal backslash header-name fixture is unsupported by the temporary filesystem: $!";
		$prepared_headers{$key} = $result;
		return $result;
	}
	else { close($probe_file) or die "Cannot close fixture-name probe: $!\n"; }
	opendir(my $listing, $directory) or die "Cannot inspect fixture directory: $!\n";
	my $literal = grep { $_ eq $probe_name } readdir($listing);
	closedir($listing);
	if (!$literal)
	{
		$result->{reason} = 'temporary filesystem does not preserve a backslash in one filename';
		$prepared_headers{$key} = $result;
		return $result;
	}
	unlink($probe) or die "Cannot remove owned fixture-name probe: $!\n";
	for my $entry (@entries)
	{
		my ($source, $name) = @$entry;
		open(my $data, '<:raw', $source) or die "Cannot read fixture payload $source: $!\n";
		local $/;
		my $bytes = <$data> // '';
		close($data) or die "Cannot close fixture payload $source: $!\n";
		my $destination = File::Spec->catfile($directory, $name);
		sysopen(my $output, $destination, O_WRONLY | O_CREAT | O_EXCL)
			or die "Cannot create owned header fixture $name: $!\n";
		binmode($output) or die "Cannot set raw fixture output: $!\n";
		print {$output} $bytes or die "Cannot write header fixture $name: $!\n";
		close($output) or die "Cannot close header fixture $name: $!\n";
	}
	$result->{args} = ['-I', $directory];
	$prepared_headers{$key} = $result;
	return $result;
}

sub header_fixture_restriction
{
	my ($base) = @_;
	return prepare_header_fixtures($base)->{reason};
}

sub header_fixture_args_for
{
	my ($base) = @_;
	my $result = prepare_header_fixtures($base);
	die "$base: $result->{reason}\n" if $result->{reason} ne '';
	return @{$result->{args}};
}


sub platform
{
	my $host = $ENV{CPPGM_TEST_PLATFORM} // ($^O eq 'darwin' ? 'macos' : $^O);
	die "Unknown test platform '$host'\n" unless $host =~ /\A(?:linux|macos)\z/;
	return $host;
}

sub restriction
{
	my ($file) = @_;
	return '' if !-f $file;
	open(my $input, '<', $file) or die "Cannot read $file: $!\n";
	my (%allowed, @reasons);
	while (my $line = <$input>)
	{
		chomp($line);
		my ($names, $reason) = split(/#/, $line, 2);
		push @reasons, $reason if defined($reason) && $reason =~ /\S/;
		for my $name (split(/\s+/, $names))
		{
			next if $name eq '';
			die "$file: unknown platform '$name'\n" unless $name =~ /\A(?:linux|macos)\z/;
			$allowed{$name} = 1;
		}
	}
	close($input);
	die "$file: list supported platforms and a # reason\n" if !%allowed || !@reasons;
	return '' if $allowed{platform()} || ($ENV{CPPGM_TEST_INCLUDE_ALL} // '') eq '1';
	my $reason = join(' ', @reasons);
	$reason =~ s/^\s+|\s+$//g;
	return 'requires ' . join('/', sort keys %allowed) . ': ' . $reason;
}

sub skip
{
	my ($label, $reason) = @_;
	$reason =~ s/[\r\n\t]+/ /g;
	my $file = $ENV{CPPGM_TEST_SKIPS_FILE};
	if (defined($file) && $file ne '')
	{
		$label = getcwd() . '/' . $label unless $label =~ m{^/};
		open(my $output, '>>', $file) or die "Cannot record platform skip in $file: $!\n";
		flock($output, LOCK_EX) or die "Cannot lock $file: $!\n";
		print $output "$label\t$reason\n";
		close($output) or die "Cannot close $file: $!\n";
	}
	else
	{
		# Discovery commands return fixture paths on stdout. Diagnostics
		# must not become apparent paths when no report file is configured.
		print STDERR "SKIP $label: $reason\n";
	}
}

sub select_tests
{
	my @selected;
	for my $test (@_)
	{
		(my $base = $test) =~ s/\.(?:t(?:\.1)?|cpp|lowir)$//;
		my $reason = restriction("$base.platforms");
		$reason = header_fixture_restriction($base) if $reason eq '';
		if ($reason ne '') { skip($test, $reason); }
		else { push @selected, $test; }
	}
	return @selected;
}

sub inspection_supported
{
	my ($base) = @_;
	my $reason = restriction("$base.inspect.platforms");
	if ($reason eq '' && !-f "$base.inspect.platforms" &&
		!-f "$base.inspect.cmd" && !-f("$base.inspect.cmd." . platform()) &&
		!-f "$base.inspect.facts" && !-f "$base.inspect.expect" && !-f "$base.inspect.plan")
	{
		my @provided = grep { -f "$base.inspect.cmd.$_" } qw(linux macos);
		$reason = 'inspection command provided only for ' . join('/', @provided)
			if @provided && ($ENV{CPPGM_TEST_INCLUDE_ALL} // '') ne '1';
	}
	return 1 if $reason eq '';
	skip("$base inspection", $reason);
	return 0;
}

sub require_platform
{
	my ($required, $label, $reason) = @_;
	return 1 if platform() eq $required || ($ENV{CPPGM_TEST_INCLUDE_ALL} // '') eq '1';
	skip($label, "requires $required: $reason");
	return 0;
}

sub host_output_oracle
{
	my ($base) = @_;
	my $file = "$base.oracle." . platform();
	$file = "$base.oracle" if !-f $file;
	return 0 if !-f $file;
	open(my $input, '<', $file) or die "Cannot read $file: $!\n";
	local $/;
	my $text = <$input>;
	close($input);
	$text =~ s/#.*$//mg;
	die "$file: expected host-output\n" unless $text =~ /\A\s*host-output\s*\z/;
	return 1;
}

sub summary
{
	my ($file) = @_;
	return if !-f $file;
	open(my $input, '<', $file) or die "Cannot read $file: $!\n";
	my %skips = map { chomp; $_ => 1 } <$input>;
	close($input);
	return if !%skips;
	print '===== PLATFORM SKIPS: ' . scalar(keys %skips) . ' (' . platform() . ") =====\n";
	my $root = getcwd() . '/';
	for my $line (sort keys %skips)
	{
		$line =~ s/^\Q$root\E//;
		$line =~ s/\t/: /;
		print "SKIP $line\n";
	}
}

1;
