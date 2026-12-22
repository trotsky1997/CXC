package CppgmBatchWorker;

use strict;
use warnings;

use Exporter 'import';
use Errno qw(EACCES EPERM ESRCH);
use File::Find;
use File::Basename qw(basename dirname);
use Fcntl qw(F_GETFD F_SETFD FD_CLOEXEC);
use IPC::Open2;
use IO::Handle;
use POSIX qw(setpgid WNOHANG);
use Text::ParseWords qw(shellwords);
use CppgmTestPlatform;

our @EXPORT_OK = qw(
  app_args_for
  clear_progress_state
  close_worker
  collect_tests
  detect_jobs
  ensure_test_app_available
  get_timeout_from_env
  input_files_with_prefix
  note_progress_state
  open_worker
  print_test_run_summary
  read_env_file
  read_word_list
  source_args_for
  resolve_host_command
  result_suffix
  run_result_name
  run_command_capture
  run_parallel_tests
  submit_cli_request
  write_file
  write_named_status
  write_named_status_code
  write_numeric_status
  system_status_to_exit_code
);

my %worker_has_process_group;
my %input_directory_entries;
my %limited_workers;

# Fixture inputs do not change during a runner invocation. Inventory each
# directory once: globbing for every fixture repeatedly scans all retained
# result namespaces as well as the source files.
sub input_files_with_prefix
{
	my ($prefix) = @_;
	my $directory = dirname($prefix);
	my $name = basename($prefix);
	if (!exists($input_directory_entries{$directory}))
	{
		opendir(my $dh, $directory) or die "Unable to read $directory: $!";
		my @entries = sort readdir($dh);
		closedir($dh);
		$input_directory_entries{$directory} = \@entries;
	}
	my $entries = $input_directory_entries{$directory};
	my ($first, $last) = (0, scalar(@$entries));
	while ($first < $last)
	{
		my $middle = int(($first + $last) / 2);
		if ($entries->[$middle] lt $name) { $first = $middle + 1; }
		else { $last = $middle; }
	}
	my $parent = $prefix =~ m{/} ? "$directory/" : '';
	my @inputs;
	while ($first < @$entries && index($entries->[$first], $name) == 0)
	{
		push @inputs, $parent . $entries->[$first++];
	}
	return @inputs;
}

# Fork from the idle parent for each item, without reloading the comparer or
# leaving a slow fixture at the end of a fixed shard. Results and diagnostics
# are collected in input order; only the parent updates the suite totals.
sub run_parallel_tests
{
	my ($tests, $jobs, $run) = @_;
	require File::Temp;
	require JSON::PP;
	my $scratch = File::Temp::tempdir('cppgm-compare-XXXXXX', TMPDIR => 1, CLEANUP => 1);
	my (%children, @results);
	my $interrupt = sub {
		my ($status) = @_;
		kill 'TERM', keys %children;
		waitpid($_, 0) for keys %children;
		exit $status;
	};
	local $SIG{INT} = sub { $interrupt->(130); };
	local $SIG{TERM} = sub { $interrupt->(143); };
	my $next = 0;
	while ($next < @$tests || %children)
	{
		while ($next < @$tests && scalar(keys %children) < $jobs)
		{
			my $index = $next++;
			STDOUT->flush();
			STDERR->flush();
			my $pid = fork();
			die "fork failed: $!" if !defined($pid);
			if ($pid == 0)
			{
				$SIG{INT} = $SIG{TERM} = 'DEFAULT';
				open(STDOUT, '>', "$scratch/$index.out") or die $!;
				open(STDERR, '>', "$scratch/$index.err") or die $!;
				my $result = $run->($tests->[$index]);
				open(my $fh, '>', "$scratch/$index.json") or die $!;
				print $fh JSON::PP::encode_json($result);
				close($fh) or die $!;
				exit 0;
			}
			$children{$pid} = $index;
		}
		my $pid = waitpid(-1, 0);
		die "waitpid failed: $!" if $pid < 0;
		my $status = $?;
		my $index = delete $children{$pid};
		if ($status != 0)
		{
			# Reap every worker before removing their shared scratch directory.
			waitpid($_, 0) for keys %children;
			open(my $fh, '<', "$scratch/$index.err") or die $!;
			print STDERR do { local $/; <$fh> };
			die "comparison worker failed for $tests->[$index]\n";
		}
		open(my $fh, '<', "$scratch/$index.json") or die $!;
		$results[$index] = JSON::PP::decode_json(do { local $/; <$fh> });
	}
	for my $index (0 .. $#$tests)
	{
		for my $stream ('out', 'err')
		{
			open(my $fh, '<', "$scratch/$index.$stream") or die $!;
			my $data = do { local $/; <$fh> };
			if ($stream eq 'out') { print STDOUT $data; }
			else { print STDERR $data; }
		}
	}
	return @results;
}

# Producer and comparer share a make invocation's inherited run ID. Plain
# script invocations retain their explicit suffix, and references are fixed.
sub result_suffix
{
	my ($suffix) = @_;
	return $suffix unless $suffix eq 'my' || $suffix eq 'check' || $suffix eq 'pp';
	return run_result_name($suffix);
}

sub run_result_name
{
	my ($suffix) = @_;
	my $id = $ENV{CPPGM_TEST_RUN_ID};
	return $suffix unless defined($id) && $id ne '';
	die "Invalid CPPGM_TEST_RUN_ID (use letters, digits, underscore or hyphen)\n"
		unless $id =~ /\A[A-Za-z0-9][A-Za-z0-9_-]{0,79}\z/;
	return "$suffix.$id";
}

sub progress_file_path
{
	my $path = $ENV{CPPGM_PROGRESS_FILE};
	return undef if !defined($path) || $path eq '';
	return $path;
}

sub sanitize_progress_field
{
	my ($value) = @_;
	$value = '' if !defined($value);
	$value =~ s/[\r\n\t]/ /g;
	return $value;
}

sub note_progress_state
{
	my ($phase, $test) = @_;
	my $path = progress_file_path();
	return if !defined($path);

	my $tmp = "$path.$$." . int(rand(1000000)) . ".tmp";
	if (open(my $fh, '>', $tmp))
	{
		print $fh join("\t",
		               time(),
		               $$,
		               sanitize_progress_field($phase),
		               sanitize_progress_field($test)) . "\n";
		close($fh);
		rename($tmp, $path) or unlink($tmp);
	}
}

sub clear_progress_state
{
	my $path = progress_file_path();
	return if !defined($path);
	unlink($path);
}

sub collect_tests
{
	my ($spec, $pattern) = @_;
	my @roots = shellwords($spec);
	die "Test path '$spec' does not exist\n" if scalar(@roots) == 0;

	my @tests;
	my %seen;
	for my $term (@roots)
	{
		my @matches = $term =~ /[*?\[]/ ? glob($term) : ($term);
		die "Test path '$term' does not exist\n" if scalar(@matches) == 0;
		for my $root (sort @matches)
		{
			die "Test path '$root' does not exist\n" if !-e $root;
			my @found;
			if (-f $root)
			{
				@found = $root =~ $pattern ? ($root) : ();
			}
			elsif (-d $root)
			{
				find(sub {
					# A `controls` or `regression` directory inside a suite
					# is a lane of its own, run by its own target.
					if (-d $_ && $_ ne $root && $_ =~ m{(?:^|/)(?:controls|regression)$})
					{
						$File::Find::prune = 1;
						return;
					}
					return if !-f $_;
					push @found, $File::Find::name if $File::Find::name =~ $pattern;
				}, $root);
				@found = sort @found;
			}

			for my $test (@found)
			{
				next if $seen{$test}++;
				push @tests, $test;
			}
		}
	}
	return CppgmTestPlatform::select_tests(@tests);
}

sub get_timeout_from_env
{
	my ($name, $default) = @_;
	my $value = $ENV{$name};
	return $default if !defined($value);
	return $default if $value !~ m/^\d+$/;
	return $value > 0 ? $value : $default;
}

sub env_flag_enabled
{
	my ($name) = @_;
	return 0 if !defined($ENV{$name});
	my $value = $ENV{$name};
	return 0 if $value eq '';
	return 0 if $value eq '0';
	return 0 if $value =~ /^(?:false|no|off)$/i;
	return 1;
}

sub print_test_run_summary
{
	my ($assignment, $tests_root, $tests) = @_;
	my $ntests = scalar(@{$tests});
	if (env_flag_enabled('CPPGM_CHECK_MODE'))
	{
		print "$assignment check: running $ntests test";
	}
	else
	{
		print "$assignment $tests_root: running $ntests test";
	}
	print "s" if $ntests != 1;
	print " ($tests->[0])" if env_flag_enabled('CPPGM_CHECK_MODE') && $ntests == 1;
	print "\n";
}

sub write_file
{
	my ($path, $contents) = @_;
	open(my $fh, '>', $path) or die "Unable to write $path: $!";
	print $fh $contents;
	close($fh) or die "Unable to close $path: $!";
}

sub write_numeric_status
{
	my ($path, $status) = @_;
	write_file($path, "$status\n");
}

sub write_named_status
{
	my ($path, $success) = @_;
	write_file($path, $success ? "EXIT_SUCCESS\n" : "EXIT_FAILURE\n");
}

sub write_named_status_code
{
	my ($path, $status) = @_;
	if (!defined($status))
	{
		write_file($path, "EXIT_FAILURE\n");
		return;
	}
	# An internal compiler error (CPPGM_EXIT_INTERNAL_ERROR) or a crash is
	# never the rejection a negative test expects.
	write_file($path, $status == 0
		? "EXIT_SUCCESS\n"
		: $status == 124
			? "EXIT_TIMEOUT\n"
			: $status == 125
				? "EXIT_OOM\n"
				: $status == 86
					? "EXIT_NOT_IMPLEMENTED\n"
					: $status == 70
						? "EXIT_INTERNAL_ERROR\n"
						: $status >= 128
							? "EXIT_SIGNAL\n"
							: "EXIT_FAILURE\n");
}

sub system_status_to_exit_code
{
	my ($status) = @_;
	return 1 if !defined($status) || $status == -1;
	return $status >> 8 if ($status & 127) == 0;
	return 128 + ($status & 127);
}

sub read_word_list
{
	my ($path) = @_;
	return () if !-f $path;

	open(my $fh, '<', $path) or die "Unable to read $path: $!";
	my $line = <$fh>;
	close($fh) or die "Unable to close $path: $!";
	return () if !defined($line);

	chomp($line);
	return shellwords($line);
}

sub command_exists
{
	my ($command) = @_;
	return 0 if !defined($command) || $command eq '';
	return -x $command if $command =~ m{/};
	for my $dir (split(/:/, $ENV{PATH} || ''))
	{
		next if !defined($dir) || $dir eq '';
		my $path = "$dir/$command";
		return 1 if -x $path;
	}
	return 0;
}

sub ensure_test_app_available
{
	my ($app, $suffix, $tests_root) = @_;
	return if command_exists($app);

	my $kind = $suffix eq 'ref' ? 'reference test app' : 'test app';
	my $message = "ERROR: $kind '$app' does not exist or is not executable.\n";

	if ($suffix eq 'ref')
	{
		my $regular_app = $app;
		$regular_app =~ s/-ref$//;
		my $test_arg = defined($tests_root) && $tests_root ne '' ? " TEST=$tests_root" : "";
		$message .= "No .ref files were written.\n";
		$message .= "Build/export the reference binary, or intentionally regenerate with the current compiler using:\n";
		$message .= "  make ref-test$test_arg REF_TEST_APP=$regular_app\n";
	}

	die $message;
}

sub resolve_host_command
{
	my ($explicit, @fallbacks) = @_;
	if (defined($explicit) && $explicit ne '')
	{
		my @words = shellwords($explicit);
		return @words if scalar(@words) != 0 && command_exists($words[0]);
	}
	for my $candidate (@fallbacks)
	{
		next if !defined($candidate) || $candidate eq '';
		return ($candidate) if command_exists($candidate);
	}
	return ();
}

sub read_env_file
{
	my ($path) = @_;
	my %env;
	return \%env if !-f $path;

	open(my $fh, '<', $path) or die "Unable to read $path: $!";
	while(my $line = <$fh>)
	{
		chomp($line);
		next if $line =~ m/^\s*$/;
		next if $line =~ m/^\s*#/;
		if ($line =~ m/^([A-Za-z_][A-Za-z0-9_]*)=(.*)$/)
		{
			$env{$1} = $2;
		}
	}
	close($fh) or die "Unable to close $path: $!";
	return \%env;
}

# The tool's arguments: CPPGM_APP_ARGS.
sub app_args_for
{
	my ($app) = @_;
	return shellwords($ENV{CPPGM_APP_ARGS} || '');
}

sub source_args_for
{
	my ($test) = @_;
	(my $base = $test) =~ s/\.(?:cpp|t(?:\.1)?)$//;
	my @files = grep { -f $_ } ("$base.cxx-standard", "$base.c-standard");
	# Without a language sidecar, the owning driver lane consumes any
	# existing .flags. Preserve plain source/LowIR requests as before.
	return CppgmTestPlatform::header_fixture_args_for($base) if !@files;
	die "Conflicting language standards for $base\n" if @files != 1;
	my $path = $files[0];
	my $is_c = $path =~ /\.c-standard$/;
	my @standards = read_word_list($path);
	my $pattern = $is_c
		? qr/\A(?:(?:c|gnu)(?:89|90|99|11|17|18|23|2x)|iso9899:(?:1990|199409|1999|2011|2017|2018|2024))\z/
		: qr/\A(?:c|gnu)\+\+(?:11|14|17|20)\z/;
	my $language = $is_c ? 'C' : 'C++';
	die "Expected one $language standard in $path\n"
		if @standards != 1 || $standards[0] !~ $pattern;
	return ("-std=$standards[0]", read_word_list("$base.flags"),
		CppgmTestPlatform::header_fixture_args_for($base));
}

sub open_worker
{
	my ($app, $mode) = @_;
	$mode //= '--batch-stdin';
	my @app_args = $mode eq '--batch-stdin' ? app_args_for($app) : ();
	my ($worker_out, $worker_in);
	my $pid = open2($worker_out,
	               $worker_in,
	               'env',
	               'WRAPPED_BATCH_STDIN=1',
	               $app,
	               @app_args,
	               $mode);
	$worker_in->autoflush(1);
	set_cloexec($worker_in, "worker stdin");
	set_cloexec($worker_out, "worker stdout");
	$worker_has_process_group{$pid} = try_set_process_group($pid);
	return ($pid, $worker_out, $worker_in);
}

sub try_set_process_group
{
	my ($pid) = @_;
	return 0 if !defined($pid) || $pid <= 0;
	return 1 if setpgid($pid, $pid);
	# The command child can establish its own group and exec before we get
	# here. Keep tracking that group so a timeout also kills descendants.
	if ($!{EACCES} || $!{EPERM})
	{
		my $group = getpgrp($pid);
		return defined($group) && $group == $pid;
	}
	return 0 if $!{ESRCH};
	die "Unable to set worker process group for $pid: $!";
}

# Worker count for a test run. Checks each named environment variable in turn
# and otherwise uses the machine width, matching run_all_tests_common.pl.
# Falling back to one worker instead made a bare `make -C paN test` run every
# test serially, which is an order of magnitude slower than the same
# assignment under `make test-report`.
sub detect_jobs
{
	my @names = @_ ? @_ : ('CPPGM_TEST_JOBS');
	for my $name (@names)
	{
		my $value = $ENV{$name};
		return $value if defined($value) && $value =~ m/^\d+$/ && $value > 0;
	}
	chomp(my $cpus = `getconf _NPROCESSORS_ONLN 2>/dev/null`);
	return $cpus if $cpus =~ m/^\d+$/ && $cpus > 0;
	return 1;
}

sub set_cloexec
{
	my ($fh, $label) = @_;
	my $flags = fcntl($fh, F_GETFD, 0);
	die "Unable to read close-on-exec flags for $label: $!" if !defined($flags);
	fcntl($fh, F_SETFD, $flags | FD_CLOEXEC)
		or die "Unable to set close-on-exec for $label: $!";
}

sub close_worker
{
	my ($pid, $worker_out, $worker_in) = @_;
	close($worker_in) or die "Unable to close worker stdin: $!";
	close($worker_out) or die "Unable to close worker stdout: $!";
	if (wait_for_pid_exit($pid, 500))
	{
		delete $worker_has_process_group{$pid};
		die "worker exited with status $?\n" if $? != 0;
		return;
	}
	force_terminate_worker($pid);
}

sub wait_for_pid_exit
{
	my ($pid, $timeout_ms) = @_;
	while ($timeout_ms > 0)
	{
		my $res = waitpid($pid, WNOHANG);
		return 1 if $res == $pid;
		return 0 if $res < 0;
		select(undef, undef, undef, 0.01);
		$timeout_ms -= 10;
	}
	return 0;
}

sub force_terminate_worker
{
	my ($pid) = @_;
	my $has_process_group = delete $worker_has_process_group{$pid};
	kill 'TERM', $pid;
	kill 'TERM', -$pid if $has_process_group;
	if (!wait_for_pid_exit($pid, 500))
	{
		kill 'KILL', $pid;
		kill 'KILL', -$pid if $has_process_group;
		waitpid($pid, 0);
	}
}

sub encode_env
{
	my ($env) = @_;
	return '' if !defined($env);
	return join(';', map {
		my $val = $env->{$_};
		$val =~ s/[\r\n\t]/ /g;
		$_ . '=' . $val
	} sort keys %{$env});
}

sub submit_cli_request
{
	my ($worker_in, $worker_out, $stdout_path, $stderr_path, $env, @args) = @_;
	my @fields = ($stdout_path, $stderr_path, '-', encode_env($env), @args);
	print {$worker_in} join("\t", @fields), "\n"
		or die "Unable to write work item: $!";
	my $status = <$worker_out>;
	die "worker exited unexpectedly\n" if !defined($status);
	chomp($status);
	return 0 if $status eq 'EXIT_SUCCESS';
	return 124 if $status eq 'EXIT_TIMEOUT';
	return 125 if $status eq 'EXIT_OOM';
	return 86 if $status eq 'EXIT_NOT_IMPLEMENTED';
	return 70 if $status eq 'EXIT_INTERNAL_ERROR';
	return 128 if $status eq 'EXIT_SIGNAL';
	return 1 if $status eq 'EXIT_FAILURE';
	return $status if $status =~ m/^\d+$/;
	die "Unexpected worker status '$status'\n";
}

# Runs a command with its output appended to files and returns its status:
# the exit status, 128 + N when signal N killed it, or 124 on timeout.
# Those overlap with real exit statuses; a caller that must tell them apart
# passes `outcome => \%outcome`, which receives `timed_out => 1`, or the
# `signal` that killed the command (0 for none) and its `exit` status.
# With `limits`, the native supervisor uses fresh capture files and throws on
# resource, signal or infrastructure failures; its outcome has `kind`/`status`.
sub run_command_capture
{
	my (%options) = @_;
	return run_limited_command_capture(%options) if $options{limits};
	my @cmd = @{$options{cmd}};
	my $outcome = $options{outcome};
	my $stdout_path = $options{stdout};
	my $stderr_path = $options{stderr};
	my $stdin_path = $options{stdin};
	my $timeout = $options{timeout};
	my $env = $options{env} || {};

	open(my $stdout_fh, '>>', $stdout_path)
		or die "Unable to write $stdout_path: $!";
	open(my $stderr_fh, '>>', $stderr_path)
		or die "Unable to write $stderr_path: $!";

	my $pid = fork();
	die "fork failed: $!" unless defined($pid);
	if ($pid == 0)
	{
		setpgid(0, 0);
		for my $name (keys %{$env})
		{
			$ENV{$name} = $env->{$name};
		}

		if (defined($stdin_path))
		{
			open(STDIN, '<', $stdin_path)
				or die "Unable to read $stdin_path: $!";
		}

		open(STDOUT, '>&', $stdout_fh)
			or die "Unable to redirect stdout: $!";
		open(STDERR, '>&', $stderr_fh)
			or die "Unable to redirect stderr: $!";

		exec {$cmd[0]} @cmd;
		die "Unable to exec $cmd[0]: $!";
	}
	my $has_process_group = try_set_process_group($pid);
	my $interrupt = sub {
		my ($status) = @_;
		kill 'KILL', -$pid if $has_process_group;
		kill 'KILL', $pid;
		waitpid($pid, 0);
		exit $status;
	};
	local $SIG{INT} = sub { $interrupt->(130); };
	local $SIG{TERM} = sub { $interrupt->(143); };

	if (defined($timeout))
	{
		my $timeout_ms = $timeout > 2147483 ? 2147483000 : $timeout * 1000;
		if (!wait_for_pid_exit($pid, $timeout_ms))
		{
			kill 'TERM', $pid;
			kill 'TERM', -$pid if $has_process_group;
			if (!wait_for_pid_exit($pid, 200))
			{
				kill 'KILL', $pid;
				kill 'KILL', -$pid if $has_process_group;
				waitpid($pid, 0);
			}
			close($stdout_fh) or die "Unable to close $stdout_path: $!";
			close($stderr_fh) or die "Unable to close $stderr_path: $!";
			%{$outcome} = (timed_out => 1) if ref($outcome) eq 'HASH';
			return 124;
		}
	}
	else
	{
		waitpid($pid, 0);
	}
	my $wait_status = $?;

	close($stdout_fh) or die "Unable to close $stdout_path: $!";
	close($stderr_fh) or die "Unable to close $stderr_path: $!";

	%{$outcome} = (timed_out => 0, signal => $wait_status & 127,
		exit => $wait_status >> 8) if ref($outcome) eq 'HASH';
	return $wait_status >> 8 if ($wait_status & 127) == 0;
	return 128 + ($wait_status & 127);
}

# This native worker is shared by requests from one Perl checker, never by
# forked checkers. The compiler-request protocol and its fast path stay separate.
sub run_limited_command_capture
{
	my (%options) = @_;
	my $supervisor = $ENV{CPPGM_TEST_SUPERVISOR} // $options{supervisor};
	die "Resource-limited command needs a native test supervisor\n" unless defined($supervisor);
	my $limits = $options{limits};
	my @numbers = ($options{timeout} * 1000, @{$limits}{qw(cpu_seconds rss_bytes file_bytes)});
	for my $number (@numbers) {
		die "Invalid command resource limit\n" unless defined($number) && $number =~ /\A[1-9][0-9]*\z/;
	}
	my $encode = sub {
		my ($value) = @_;
		die "NUL in command argument\n" if !defined($value) || index($value, "\0") >= 0;
		utf8::encode($value) if utf8::is_utf8($value);
		return unpack('H*', $value);
	};
	my @args = @{$options{cmd}};
	my $env = $options{env} // {};
	my @keys = sort keys %$env;
	my @fields = ('exec-v1', @numbers,
		map { $encode->($_) } ($options{stdin} // '/dev/null', $options{stdout}, $options{stderr}));
	push @fields, scalar(@args), map { $encode->($_) } @args;
	push @fields, scalar(@keys);
	push @fields, $encode->($_), $encode->($env->{$_}) for @keys;
	my $request = join("\t", @fields) . "\n";
	die "Command request exceeds protocol limit\n" if length($request) > 4 * 1024 * 1024;
	my $key = "$$:$supervisor";
	$limited_workers{$key} //= [$$, open_worker($supervisor, '--batch-exec-v1')];
	my (undef, $pid, $reader, $writer) = @{$limited_workers{$key}};
	my $interrupt = sub {
		my ($status) = @_;
		delete $limited_workers{$key};
		force_terminate_worker($pid);
		exit $status;
	};
	local $SIG{INT} = sub { $interrupt->(130) };
	local $SIG{TERM} = sub { $interrupt->(143) };
	local $SIG{ALRM} = sub {
		delete $limited_workers{$key};
		force_terminate_worker($pid);
		die "Native command supervisor did not respond\n";
	};
	alarm(int($options{timeout}) + 5);
	my $reply;
	my $submitted = eval {
		print {$writer} $request or die "Cannot submit resource-limited command: $!\n";
		$reply = <$reader>;
		1;
	};
	my $failure = $@;
	alarm(0);
	die $failure unless $submitted;
	die "Invalid response from native command supervisor\n"
		unless defined($reply) && $reply =~ /\Aexec-v1\t([0-9]+)\t([a-z]+)\n\z/;
	my ($status, $kind) = ($1, $2);
	if (ref($options{outcome}) eq 'HASH') {
		%{$options{outcome}} = (kind => $kind, status => 0 + $status);
	}
	# A resource/worker failure never counts as a compiler rejection or guest
	# trap, even if the child printed a diagnostic before it stopped.
	die "Command failed ($kind, $status): $args[0]\n"
		unless $kind eq 'exit';
	die "Command stopped with an internal compiler error ($status): $args[0]\n"
		if defined($options{internal_error}) && $status == $options{internal_error};
	return $status;
}

END {
	my $exit_status = $?;
	for my $worker (values %limited_workers) {
		next unless $worker->[0] == $$;
		close_worker(@{$worker}[1 .. 3]);
	}
	$? = $exit_status;
}

1;
