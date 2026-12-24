// SPDX-License-Identifier: Apache-2.0
module;
#include <cx/std.hpp>

export module std;

export
{
	using ::operator new, ::operator new[], ::operator delete, ::operator delete[];
	using ::ffs, ::ffsl, ::ffsll, ::strcasecmp, ::strncasecmp, ::bcmp, ::bcopy, ::bzero;
	using ::strdup, ::strndup;
	using ::memccpy, ::memset_explicit;
}

export namespace std
{
	// core
	using std::size_t, std::ptrdiff_t, std::byte, std::to_integer, std::nullptr_t, std::max_align_t;
	using std::source_location;
	using std::locale, std::ctype_base, std::ctype, std::numpunct, std::collate, std::use_facet, std::has_facet;

	// standalone byte streams and integer/string formatting
	using std::FILE, std::va_list;
	using std::fopen, std::fclose, std::fread, std::fwrite, std::fflush;
    using std::ungetc, std::fpos_t, std::fgetpos, std::fsetpos, std::tmpfile, std::perror;
    using std::mbstate_t, std::mbsinit, std::mbrtowc, std::mbrlen, std::wcrtomb, std::mbsrtowcs, std::wcsrtombs;
    using std::mbrtoc16, std::c16rtomb, std::mbrtoc32, std::c32rtomb, std::btowc, std::wctob;
    using std::fwide, std::fgetwc, std::getwc, std::getwchar, std::fputwc, std::putwc, std::putwchar, std::ungetwc, std::fgetws, std::fputws;
    using std::wcslen, std::wcscpy, std::wcsncpy, std::wcscat, std::wcsncat, std::wcstok, std::wcspbrk;
    using std::wcschr, std::wcsrchr, std::wcsstr, std::wcscmp, std::wcsncmp, std::wcsspn, std::wcscspn;
	using std::fseek, std::ftell, std::rewind, std::feof, std::ferror, std::clearerr;
	using std::fgetc, std::getc, std::getchar, std::fputc, std::putc, std::putchar;
	using std::fgets, std::fputs, std::puts;
	using std::snprintf, std::vsnprintf, std::fprintf, std::vfprintf, std::printf, std::vprintf;

	// integer conversion and ctype
	using std::strtol, std::strtoul, std::strtoll, std::strtoull;
	using std::atoi, std::atol, std::atoll, std::getenv;
	using std::strtof, std::strtod, std::atof;
	using std::strdup, std::strndup;
	using std::sinh, std::sinhf, std::cosh, std::coshf, std::tanh, std::tanhf;
	using std::asinh, std::asinhf, std::acosh, std::acoshf, std::atanh, std::atanhf;
	using std::memccpy, std::memset_explicit;
	using std::log10, std::log10f, std::roundeven, std::roundevenf;
	using std::wcslen, std::wcscmp, std::wcsncmp, std::wcscpy, std::wcsncpy;
	using std::wcschr, std::wcsrchr, std::wcsspn, std::wcscspn;
	using std::wmemcpy, std::wmemmove, std::wmemcmp, std::wmemset, std::wmemchr;
	using std::fabs, std::fabsf, std::copysign, std::copysignf;
    using std::trunc, std::truncf, std::floor, std::floorf, std::ceil, std::ceilf, std::round, std::roundf;
    using std::fmin, std::fminf, std::fmax, std::fmaxf, std::fdim, std::fdimf;
    using std::fdiml;
    using std::frexp, std::frexpf, std::ldexp, std::ldexpf, std::scalbn, std::scalbnf, std::modf, std::modff;
    using std::fmod, std::fmodf, std::remainder, std::remainderf, std::sqrt, std::sqrtf;
    using std::nextafter, std::nextafterf, std::ilogb, std::ilogbf, std::logb, std::logbf;
    using std::nexttoward, std::nexttowardf, std::nexttowardl;
    using std::ilogbl;
    using std::exp, std::expf, std::exp2, std::exp2f, std::log, std::logf, std::log2, std::log2f;
    using std::sin, std::sinf, std::cos, std::cosf, std::tan, std::tanf;
    using std::hypot, std::hypotf, std::pow, std::powf;
    using std::asin, std::asinf, std::acos, std::acosf, std::atan, std::atanf, std::atan2, std::atan2f;
    using std::remquo, std::remquof, std::expm1, std::expm1f, std::log1p, std::log1pf;
    using std::cbrt, std::cbrtf, std::erf, std::erff, std::erfc, std::erfcf, std::scalbln, std::scalblnf;
    using std::timespec_getres, std::full_extent_t, std::full_extent, std::submdspan, std::strided_slice;
	using std::isalnum, std::isalpha, std::isblank, std::iscntrl, std::isdigit, std::isgraph;
	using std::islower, std::isprint, std::ispunct, std::isspace, std::isupper, std::isxdigit;
	using std::tolower, std::toupper;
	using std::wint_t, std::wctype_t, std::wctrans_t;
	using std::iswalnum, std::iswalpha, std::iswblank, std::iswcntrl, std::iswdigit, std::iswgraph;
	using std::iswlower, std::iswprint, std::iswpunct, std::iswspace, std::iswupper, std::iswxdigit;
	using std::towlower, std::towupper, std::wctype, std::iswctype, std::wctrans, std::towctrans;
	using std::int8_t, std::uint8_t, std::int16_t, std::uint16_t, std::int32_t, std::uint32_t, std::int64_t;
	using std::uint64_t, std::intmax_t, std::uintmax_t, std::intptr_t, std::uintptr_t, std::numeric_limits;
	using std::initializer_list, std::strong_ordering, std::partial_ordering, std::weak_ordering;
	using std::compare_three_way;

	// arithmetic
	using std::add_sat, std::sub_sat, std::mul_sat, std::div_sat, std::saturate_cast;
	using std::endian, std::bit_cast, std::byteswap, std::popcount, std::countr_zero, std::countl_zero;
	using std::countr_one, std::countl_one, std::has_single_bit, std::bit_ceil, std::bit_floor, std::bit_width;
	using std::rotl, std::rotr;

	// memory
	using std::nothrow_t, std::nothrow, std::align_val_t, std::get_new_handler, std::set_new_handler;
	using std::new_handler, std::terminate_handler, std::get_terminate, std::set_terminate, std::terminate;
	using std::exception, std::bad_exception, std::bad_cast, std::bad_typeid, std::bad_alloc, std::bad_array_new_length;
	using std::uncaught_exceptions, std::construct_at, std::destroy_at, std::addressof, std::to_address;
	using std::launder, std::unique_ptr, std::default_delete, std::make_unique, std::allocator;
	using std::make_unique_for_overwrite, std::make_shared_for_overwrite, std::allocator_traits, std::pointer_traits;
	using std::allocation_result, std::make_shared, std::allocate_shared, std::shared_ptr, std::weak_ptr;
	using std::enable_shared_from_this, std::get_deleter, std::owner_less, std::owner_equal, std::owner_hash;
	using std::static_pointer_cast, std::const_pointer_cast, std::reinterpret_pointer_cast;

	// owning callbacks and sequences
    using std::function, std::move_only_function, std::deque;
    using std::function_ref, std::copyable_function, std::generator, std::indirect, std::valarray, std::slice;
    using std::complex, std::real, std::imag, std::norm, std::conj, std::abs, std::arg, std::polar, std::proj;
    using std::seed_seq, std::linear_congruential_engine, std::mersenne_twister_engine;
    using std::minstd_rand0, std::minstd_rand, std::mt19937, std::mt19937_64, std::default_random_engine;
    using std::uniform_int_distribution, std::uniform_real_distribution, std::bernoulli_distribution, std::normal_distribution;
    using std::unordered_map, std::unordered_set;
    using std::promise, std::future, std::shared_future, std::packaged_task, std::future_status, std::future_errc;
    using std::async, std::launch;

	// containers
	using std::ios_base, std::basic_ios, std::ios, std::wios, std::streamsize, std::streamoff, std::streampos, std::wstreampos;
	using std::io_errc, std::iostream_category;
	using std::basic_streambuf, std::streambuf, std::wstreambuf;
	using std::basic_ostream, std::basic_istream, std::basic_iostream, std::ostream, std::istream, std::iostream;
	using std::wostream, std::wistream, std::wiostream;
	using std::basic_stringbuf, std::basic_istringstream, std::basic_ostringstream, std::basic_stringstream;
	using std::stringbuf, std::istringstream, std::ostringstream, std::stringstream;
	using std::wstringbuf, std::wistringstream, std::wostringstream, std::wstringstream;
	using std::basic_filebuf, std::basic_ifstream, std::basic_ofstream, std::basic_fstream;
	using std::filebuf, std::ifstream, std::ofstream, std::fstream;
	using std::basic_syncbuf, std::basic_osyncstream, std::syncbuf, std::wsyncbuf, std::osyncstream, std::wosyncstream;
	using std::basic_spanbuf, std::basic_ispanstream, std::basic_ospanstream, std::basic_spanstream;
	using std::spanbuf, std::ispanstream, std::ospanstream, std::spanstream;
	using std::wspanbuf, std::wispanstream, std::wospanstream, std::wspanstream;
	using std::emit_on_flush, std::noemit_on_flush, std::flush_emit;
	using std::cin, std::cout, std::cerr, std::clog, std::endl, std::ends, std::flush, std::ws, std::getline;
	using std::dec, std::hex, std::oct, std::fixed, std::scientific, std::hexfloat, std::defaultfloat;
	using std::left, std::right, std::internal, std::boolalpha, std::noboolalpha, std::showbase, std::noshowbase;
	using std::showpos, std::noshowpos, std::showpoint, std::noshowpoint, std::uppercase, std::nouppercase;
	using std::skipws, std::noskipws, std::unitbuf, std::nounitbuf;
	using std::setw, std::setprecision, std::setfill, std::setbase, std::setiosflags, std::resetiosflags, std::quoted;
	using std::from_range_t, std::from_range, std::erase, std::erase_if;
	using std::bitset;
	using std::inplace_vector;
	using std::hive;
	using std::list, std::forward_list;
	using std::stack, std::queue, std::priority_queue;
	using std::operator&, std::operator|, std::operator^;
	using std::flat_set, std::flat_map, std::sorted_unique_t, std::sorted_unique;
	using std::array, std::get, std::to_array, std::span, std::dynamic_extent, std::as_bytes;
	using std::as_writable_bytes, std::vector, std::basic_string, std::string, std::wstring, std::u8string;
	using std::u16string, std::u32string, std::basic_string_view, std::string_view, std::wstring_view;
	using std::u8string_view, std::u16string_view, std::u32string_view, std::optional, std::nullopt;
	using std::nullopt_t, std::make_optional, std::expected, std::unexpected, std::unexpect, std::unexpect_t;
	using std::variant, std::monostate, std::variant_npos, std::variant_size, std::variant_size_v;
	using std::variant_alternative, std::variant_alternative_t, std::visit, std::holds_alternative;
	using std::get_if;
	using std::any, std::any_cast, std::make_any, std::bad_any_cast;

	// formatting
	using std::to_chars, std::to_chars_result, std::from_chars, std::from_chars_result, std::chars_format, std::errc;
	using std::basic_format_string, std::format_string, std::format, std::format_to, std::print, std::println;
	using std::format_to_n, std::format_to_n_result, std::formatted_size;
	using std::format_error, std::runtime_format, std::runtime_format_string;
	using std::regex_traits, std::basic_regex, std::regex, std::wregex, std::regex_error;
	using std::sub_match, std::match_results, std::csub_match, std::wcsub_match, std::ssub_match, std::wssub_match;
	using std::cmatch, std::wcmatch, std::smatch, std::wsmatch, std::regex_match, std::regex_search;
	using std::regex_iterator, std::cregex_iterator, std::wcregex_iterator, std::sregex_iterator, std::wsregex_iterator, std::regex_replace;
	using std::regex_token_iterator, std::cregex_token_iterator, std::wcregex_token_iterator, std::sregex_token_iterator, std::wsregex_token_iterator;
	namespace regex_constants
	{
		using std::regex_constants::syntax_option_type, std::regex_constants::match_flag_type, std::regex_constants::error_type;
		using std::regex_constants::ECMAScript, std::regex_constants::basic, std::regex_constants::extended;
		using std::regex_constants::awk, std::regex_constants::grep, std::regex_constants::egrep;
		using std::regex_constants::icase, std::regex_constants::nosubs, std::regex_constants::optimize, std::regex_constants::collate, std::regex_constants::multiline;
		using std::regex_constants::match_default, std::regex_constants::match_not_bol, std::regex_constants::match_not_eol;
		using std::regex_constants::match_not_bow, std::regex_constants::match_not_eow, std::regex_constants::match_any;
		using std::regex_constants::match_not_null, std::regex_constants::match_continuous, std::regex_constants::match_prev_avail;
		using std::regex_constants::format_default, std::regex_constants::format_sed, std::regex_constants::format_no_copy, std::regex_constants::format_first_only;
		using std::regex_constants::error_collate, std::regex_constants::error_ctype, std::regex_constants::error_escape, std::regex_constants::error_backref;
		using std::regex_constants::error_brack, std::regex_constants::error_paren, std::regex_constants::error_brace, std::regex_constants::error_badbrace;
		using std::regex_constants::error_range, std::regex_constants::error_space, std::regex_constants::error_badrepeat, std::regex_constants::error_complexity, std::regex_constants::error_stack;
		using std::regex_constants::operator|, std::regex_constants::operator&, std::regex_constants::operator^, std::regex_constants::operator~;
		using std::regex_constants::operator|=, std::regex_constants::operator&=, std::regex_constants::operator^=;
	}
	using std::error_code, std::error_condition, std::error_category, std::system_error;
	using std::logic_error, std::runtime_error, std::domain_error, std::invalid_argument, std::length_error, std::out_of_range;
	using std::range_error, std::overflow_error, std::underflow_error;
	using std::generic_category, std::system_category, std::make_error_code, std::make_error_condition;
	using std::is_error_code_enum, std::is_error_code_enum_v, std::is_error_condition_enum, std::is_error_condition_enum_v;
	namespace filesystem
	{
		using std::filesystem::path, std::filesystem::filesystem_error, std::filesystem::file_type, std::filesystem::file_status;
		using std::filesystem::perms, std::filesystem::copy_options, std::filesystem::u8path;
		using std::filesystem::status, std::filesystem::symlink_status, std::filesystem::status_known, std::filesystem::exists;
		using std::filesystem::is_regular_file, std::filesystem::is_directory, std::filesystem::is_symlink;
		using std::filesystem::is_block_file, std::filesystem::is_character_file, std::filesystem::is_fifo, std::filesystem::is_socket, std::filesystem::is_other;
		using std::filesystem::file_size, std::filesystem::hard_link_count, std::filesystem::equivalent;
		using std::filesystem::create_directory, std::filesystem::create_directories, std::filesystem::remove;
		using std::filesystem::rename, std::filesystem::resize_file, std::filesystem::copy_file;
		using std::filesystem::copy, std::filesystem::copy_symlink, std::filesystem::remove_all;
		using std::filesystem::current_path, std::filesystem::absolute, std::filesystem::temp_directory_path;
		using std::filesystem::directory_entry, std::filesystem::directory_iterator, std::filesystem::directory_options;
        using std::filesystem::recursive_directory_iterator, std::filesystem::canonical, std::filesystem::weakly_canonical;
        using std::filesystem::relative, std::filesystem::proximate, std::filesystem::read_symlink;
        using std::filesystem::create_symlink, std::filesystem::create_directory_symlink, std::filesystem::create_hard_link;
        using std::filesystem::perm_options, std::filesystem::permissions, std::filesystem::space_info, std::filesystem::space;
        using std::filesystem::file_time_type, std::filesystem::last_write_time;
		using std::filesystem::is_empty, std::filesystem::begin, std::filesystem::end;
		using std::filesystem::operator|, std::filesystem::operator&, std::filesystem::operator^, std::filesystem::operator~;
		using std::filesystem::operator|=, std::filesystem::operator&=, std::filesystem::operator^=;
	}

	// utility
	using std::pair, std::make_pair, std::tuple, std::make_tuple, std::forward_as_tuple, std::apply;
	using std::tuple_cat, std::tie, std::tuple_size, std::tuple_element, std::tuple_size_v;
	using std::tuple_element_t, std::ignore, std::integer_sequence, std::index_sequence;
	using std::make_index_sequence, std::make_integer_sequence, std::index_sequence_for, std::move;
	using std::forward, std::forward_like, std::exchange, std::swap, std::declval, std::as_const;
	using std::move_if_noexcept, std::in_place, std::in_place_t, std::in_place_type, std::in_place_type_t;
	using std::in_place_index, std::in_place_index_t, std::cmp_equal, std::cmp_not_equal, std::cmp_greater;
	using std::cmp_greater_equal, std::cmp_less, std::cmp_less_equal, std::in_range, std::to_underlying;
	using std::unreachable, std::identity, std::invoke, std::invoke_result, std::invoke_result_t, std::ref;
	using std::cref, std::reference_wrapper, std::hash, std::less, std::greater, std::equal_to;
	using std::not_equal_to, std::plus, std::minus, std::multiplies, std::divides, std::modulus, std::negate;
	using std::logical_not, std::logical_and, std::logical_or;

	// iterator
	using std::begin, std::cbegin, std::end, std::cend, std::rbegin, std::rend, std::crbegin, std::crend;
	using std::size, std::ssize, std::empty, std::data, std::back_inserter, std::front_inserter, std::inserter;
	using std::reverse_iterator, std::make_reverse_iterator, std::move_iterator, std::make_move_iterator;
	using std::next, std::prev, std::advance, std::distance, std::iterator_traits, std::iter_value_t;
	using std::iter_reference_t, std::iter_difference_t, std::contiguous_iterator, std::random_access_iterator;
	using std::bidirectional_iterator, std::forward_iterator, std::input_iterator, std::output_iterator;
	using std::sentinel_for, std::sized_sentinel_for, std::default_sentinel_t, std::default_sentinel;
	using std::unreachable_sentinel_t, std::unreachable_sentinel, std::counted_iterator, std::move_sentinel;
	using std::iter_rvalue_reference_t, std::input_iterator_tag, std::output_iterator_tag;
	using std::forward_iterator_tag, std::bidirectional_iterator_tag, std::random_access_iterator_tag;
	using std::contiguous_iterator_tag;

	// algorithms
	using std::copy, std::copy_n, std::copy_if, std::copy_backward, std::move_backward, std::fill, std::fill_n;
	using std::generate, std::generate_n, std::for_each, std::for_each_n, std::transform, std::equal;
	using std::mismatch, std::find, std::find_if, std::find_if_not, std::all_of, std::any_of, std::none_of;
	using std::remove, std::remove_if, std::remove_copy, std::remove_copy_if, std::replace, std::replace_if;
	using std::reverse, std::rotate, std::sort, std::is_sorted, std::lower_bound, std::upper_bound;
	using std::binary_search, std::min, std::max, std::minmax, std::min_element, std::max_element;
	using std::minmax_element, std::clamp, std::count, std::count_if, std::search;
	using std::lexicographical_compare, std::swap_ranges, std::unique, std::partition, std::is_partitioned;
	using std::includes, std::accumulate, std::iota, std::reduce, std::gcd, std::lcm, std::midpoint;
	using std::inner_product, std::partial_sum;
	using std::adjacent_difference, std::transform_reduce, std::inclusive_scan, std::exclusive_scan;
	using std::transform_inclusive_scan, std::transform_exclusive_scan;

	// durations and standalone clocks
	using std::ratio, std::pico, std::nano, std::micro, std::milli, std::centi, std::deci;
	using std::ratio_add, std::ratio_subtract, std::ratio_multiply, std::ratio_divide;
	using std::ratio_equal, std::ratio_not_equal, std::ratio_less, std::ratio_less_equal, std::ratio_greater, std::ratio_greater_equal;
	using std::ratio_equal_v, std::ratio_not_equal_v, std::ratio_less_v, std::ratio_less_equal_v, std::ratio_greater_v, std::ratio_greater_equal_v;
	using std::atto, std::femto, std::deca, std::hecto, std::kilo, std::mega, std::giga, std::tera, std::peta, std::exa;
	namespace chrono
	{
		using std::chrono::duration, std::chrono::duration_cast, std::chrono::nanoseconds;
		using std::chrono::microseconds, std::chrono::milliseconds, std::chrono::seconds;
		using std::chrono::minutes, std::chrono::hours;
		using std::chrono::time_point, std::chrono::time_point_cast;
		using std::chrono::system_clock, std::chrono::steady_clock, std::chrono::high_resolution_clock;
		using std::chrono::sys_time, std::chrono::sys_seconds;
		using std::chrono::floor, std::chrono::ceil, std::chrono::round, std::chrono::abs;
		using std::chrono::operator==, std::chrono::operator<=>, std::chrono::operator+;
		using std::chrono::operator-, std::chrono::operator*, std::chrono::operator/, std::chrono::operator%;
	}
	inline namespace literals
	{
		inline namespace chrono_literals
		{
			using std::chrono_literals::operator""h, std::chrono_literals::operator""min;
			using std::chrono_literals::operator""s, std::chrono_literals::operator""ms;
			using std::chrono_literals::operator""us, std::chrono_literals::operator""ns;
		}
	}

	// threads
	using std::cv_status;
	using std::latch, std::barrier;
    using std::stop_source, std::stop_token, std::stop_callback, std::nostopstate_t, std::nostopstate;
	using std::condition_variable, std::condition_variable_any, std::notify_all_at_thread_exit;
	using std::thread, std::jthread, std::mutex, std::timed_mutex, std::recursive_mutex, std::recursive_timed_mutex, std::shared_mutex, std::shared_timed_mutex, std::lock_guard, std::unique_lock, std::shared_lock;
	using std::counting_semaphore, std::binary_semaphore, std::once_flag, std::call_once;
	using std::defer_lock, std::defer_lock_t, std::adopt_lock, std::adopt_lock_t, std::try_to_lock, std::try_to_lock_t;
	namespace this_thread
	{
		using std::this_thread::yield, std::this_thread::get_id;
	}

	// atomics
	using std::atomic, std::atomic_flag, std::atomic_ref, std::memory_order, std::memory_order_relaxed;
	using std::memory_order_seq_cst, std::memory_order_acquire, std::memory_order_release;
	using std::memory_order_acq_rel;

	// concepts
	using std::same_as, std::derived_from, std::convertible_to, std::common_reference_with, std::common_with;
	using std::integral, std::signed_integral, std::unsigned_integral, std::floating_point;
	using std::assignable_from, std::swappable, std::destructible, std::constructible_from;
	using std::default_initializable, std::move_constructible, std::copy_constructible;
	using std::equality_comparable, std::totally_ordered, std::movable, std::copyable, std::semiregular;
	using std::regular, std::invocable, std::regular_invocable, std::predicate, std::relation;
	using std::strict_weak_order;

	// types
	using std::true_type, std::false_type, std::integral_constant, std::bool_constant, std::type_identity;
	using std::type_identity_t, std::conditional, std::conditional_t, std::enable_if, std::enable_if_t;
	using std::void_t, std::remove_cvref, std::remove_cvref_t, std::remove_const_t, std::remove_reference_t;
	using std::remove_cv_t, std::remove_pointer_t, std::remove_extent_t, std::add_const_t, std::add_pointer_t;
	using std::make_signed_t, std::make_unsigned_t, std::common_type, std::common_type_t;
	using std::common_reference_t, std::decay, std::decay_t, std::underlying_type_t;
	using std::is_constant_evaluated, std::conjunction, std::disjunction, std::negation;

	// traits
	using std::is_same, std::is_same_v, std::is_void, std::is_void_v, std::is_arithmetic, std::is_arithmetic_v;
	using std::is_integral, std::is_integral_v, std::is_signed, std::is_signed_v, std::is_unsigned;
	using std::is_unsigned_v, std::is_floating_point, std::is_floating_point_v, std::is_scalar;
	using std::is_scalar_v, std::is_array, std::is_array_v, std::is_pointer, std::is_pointer_v, std::is_enum;
	using std::is_enum_v, std::is_class, std::is_class_v, std::is_const, std::is_const_v, std::is_reference;
	using std::is_reference_v, std::is_lvalue_reference, std::is_lvalue_reference_v, std::is_rvalue_reference;
	using std::is_rvalue_reference_v, std::is_trivially_copyable, std::is_trivially_copyable_v;
	using std::is_trivial, std::is_trivial_v, std::is_standard_layout, std::is_standard_layout_v;
	using std::is_base_of, std::is_base_of_v, std::is_constructible, std::is_constructible_v;
	using std::is_copy_constructible, std::is_copy_constructible_v, std::is_move_constructible;
	using std::is_move_constructible_v, std::is_convertible, std::is_convertible_v, std::is_invocable;
	using std::is_invocable_v;

	namespace ranges
	{
		using std::ranges::to, std::ranges::ref_view, std::ranges::owning_view, std::ranges::range_adaptor_closure;
		using std::ranges::zip_view, std::ranges::slide_view;
		using std::ranges::cartesian_product_view, std::ranges::concat_view, std::ranges::join_with_view, std::ranges::fold_left, std::ranges::fold_left_first;
		using std::ranges::enumerate_view, std::ranges::chunk_by_view, std::ranges::stride_view;
		using std::ranges::chunk_view;
		using std::ranges::range_difference_t, std::ranges::range_size_t, std::ranges::range_rvalue_reference_t;
		using std::ranges::begin, std::ranges::end, std::ranges::cbegin, std::ranges::cend, std::ranges::data;
		using std::ranges::size, std::ranges::ssize, std::ranges::empty, std::ranges::distance;
		using std::ranges::advance, std::ranges::next, std::ranges::prev, std::ranges::range;
		using std::ranges::iterator_t, std::ranges::range_value_t, std::ranges::range_reference_t;
		using std::ranges::forward_range, std::ranges::bidirectional_range, std::ranges::common_range;
		using std::ranges::sentinel_t, std::ranges::subrange, std::ranges::subrange_kind;
		// Keep iterator CPOs separate from the hidden friends introduced by views.
		inline namespace _Cpo { using std::ranges::_Cpo::iter_move, std::ranges::_Cpo::iter_swap; }
		using std::ranges::input_range, std::ranges::random_access_range, std::ranges::contiguous_range;
		using std::ranges::sized_range, std::ranges::view, std::ranges::borrowed_range, std::ranges::all_of;
		using std::ranges::any_of, std::ranges::none_of, std::ranges::find, std::ranges::find_if;
		using std::ranges::find_if_not, std::ranges::for_each, std::ranges::copy, std::ranges::copy_n;
		using std::ranges::copy_if, std::ranges::move, std::ranges::equal, std::ranges::sort;
		using std::ranges::is_sorted, std::ranges::reverse, std::ranges::transform, std::ranges::max;
		using std::ranges::min, std::ranges::max_element, std::ranges::min_element, std::ranges::count;
		using std::ranges::count_if, std::ranges::fill, std::ranges::remove, std::ranges::remove_if;
		using std::ranges::lower_bound, std::ranges::upper_bound;
	}

	namespace ranges::views
	{
		using std::ranges::views::as_rvalue, std::ranges::views::as_const, std::ranges::views::common;
		using std::ranges::views::join, std::ranges::views::split, std::ranges::views::zip;
		using std::ranges::views::slide;
		using std::ranges::views::cartesian_product, std::ranges::views::concat, std::ranges::views::join_with;
		using std::ranges::views::chunk_by, std::ranges::views::stride;
		using std::ranges::views::chunk;
		using std::ranges::views::enumerate, std::ranges::views::take_while, std::ranges::views::drop_while;
		using std::ranges::views::all, std::ranges::views::filter, std::ranges::views::transform;
		using std::ranges::views::iota, std::ranges::views::take, std::ranges::views::drop;
		using std::ranges::views::reverse, std::ranges::views::single, std::ranges::views::empty;
	}

	namespace numbers
	{
		using std::numbers::pi, std::numbers::pi_v, std::numbers::e, std::numbers::e_v, std::numbers::sqrt2;
		using std::numbers::sqrt2_v, std::numbers::ln2, std::numbers::ln2_v;
		using std::numbers::log2e, std::numbers::log2e_v, std::numbers::log10e, std::numbers::log10e_v;
		using std::numbers::inv_pi, std::numbers::inv_pi_v, std::numbers::inv_sqrtpi, std::numbers::inv_sqrtpi_v;
		using std::numbers::ln10, std::numbers::ln10_v, std::numbers::sqrt3, std::numbers::sqrt3_v;
		using std::numbers::inv_sqrt3, std::numbers::inv_sqrt3_v, std::numbers::egamma, std::numbers::egamma_v;
		using std::numbers::phi, std::numbers::phi_v;
	}
	namespace linalg
	{
		using std::linalg::copy, std::linalg::scale, std::linalg::add, std::linalg::dot;
		using std::linalg::matrix_vector_product, std::linalg::matrix_product;
	}

	// operators
	using std::operator==, std::operator<=>, std::operator!=, std::operator<, std::operator+, std::operator-;
	using std::operator&, std::operator|, std::operator^, std::operator~, std::operator<<, std::operator>>;
	using std::operator&=, std::operator|=, std::operator^=, std::operator<<=, std::operator>>=;

	namespace views = ranges::views;
	inline namespace literals
	{
		inline namespace string_literals { using std::literals::string_literals::operator""s; }
		inline namespace string_view_literals { using std::literals::string_view_literals::operator""sv; }
	}
}


// Standalone typed text/calendar/line interfaces retain their cx namespaces.
export {
    using ::cx_utf_status, ::cx_utf_result;
    using ::CX_UTF_OK, ::CX_UTF_INVALID_INPUT, ::CX_UTF_OUTPUT_TOO_SMALL;
    using ::cx_utf8_decode_one, ::cx_utf8_to_utf16, ::cx_utf16_to_utf8;
    using ::cx_utf8_to_utf32, ::cx_utf32_to_utf8;
    using ::getline, ::getdelim;
}
export namespace cx::text {
    using cx::text::utf8_to_utf32, cx::text::utf32_to_utf8;
}
export namespace cx {
    using cx::checked_add, cx::checked_sub, cx::checked_mul;
    using cx::polymorphic, cx::range;
    using cx::integer_magnitude_error, cx::integer_magnitude_error_message;
    using cx::integer_magnitude, cx::checked_abs, cx::fold_left, cx::fold_left_first;
    using cx::saturating_error, cx::add_sat, cx::sub_sat, cx::mul_sat, cx::div_sat, cx::saturate_cast;
    using cx::checked_div, cx::checked_cast;
}
export namespace cx::ranges { using cx::ranges::fold_left, cx::ranges::fold_left_first; }
export namespace cx::rt {
    using cx::rt::stdc_leading_zeros, cx::rt::stdc_leading_ones, cx::rt::stdc_trailing_zeros, cx::rt::stdc_trailing_ones;
    using cx::rt::stdc_first_leading_zero, cx::rt::stdc_first_leading_one, cx::rt::stdc_first_trailing_zero, cx::rt::stdc_first_trailing_one;
    using cx::rt::stdc_count_zeros, cx::rt::stdc_count_ones, cx::rt::stdc_has_single_bit, cx::rt::stdc_bit_width, cx::rt::stdc_bit_floor, cx::rt::stdc_bit_ceil;
}
export namespace cx::regex {
    using cx::regex::limits, cx::regex::try_compile, cx::regex::try_match, cx::regex::try_search, cx::regex::try_begin, cx::regex::try_advance, cx::regex::try_tokens;
}
export namespace cx::calendar {
    using cx::calendar::fields, cx::calendar::parse_status, cx::calendar::parse_result;
    using cx::calendar::format_status, cx::calendar::time_status;
    using cx::calendar::cx_calendar_from_unix, cx::calendar::cx_calendar_to_unix;
    using cx::calendar::cx_calendar_parse_iso8601, cx::calendar::parse_iso8601;
    using cx::calendar::cx_calendar_format_utc, cx::calendar::cx_time_now;
    using cx::calendar::cx_time_gmtime, cx::calendar::cx_time_timegm, cx::calendar::cx_time_difference;
}
export namespace cxstdio {
    using cxstdio::line_status, cxstdio::line_result, cxstdio::write_result;
    using cxstdio::read_line, cxstdio::write_span;
}

export { using ::cx_math_sincos; }
export namespace cx::math {
    using cx::math::trig_maximum_argument, cx::math::trig_absolute_error_budget;
    using cx::math::trig_float_absolute_error_budget;
}

export namespace cx::future { using cx::future::result, cx::future::message, cx::future::launch_errc, cx::future::launch_result, cx::future::try_async; }

export namespace std::pmr
{
    using std::pmr::memory_resource, std::pmr::polymorphic_allocator, std::pmr::monotonic_buffer_resource;
    using std::pmr::pool_options, std::pmr::unsynchronized_pool_resource, std::pmr::synchronized_pool_resource;
    using std::pmr::new_delete_resource, std::pmr::null_memory_resource;
    using std::pmr::get_default_resource, std::pmr::set_default_resource;
    using std::pmr::operator==, std::pmr::operator!=;
}

export namespace std { using std::extents, std::dextents, std::layout_right, std::layout_left, std::layout_stride, std::default_accessor, std::mdspan; }

export { using ::cx_qsort_context, ::cx_bsearch_context; }

export namespace std { using std::wmemcpy, std::wmemmove, std::wmemset, std::wmemcmp, std::wmemchr, std::wcscoll, std::wcsxfrm; }
export { using ::cx_utf16_mbstate, ::cx_mbrtoc16, ::cx_c16rtomb, ::cx_utf16_mbstate_reset, ::cx_utf16_mbstate_is_initial; }
export namespace cx::text { using cx::text::mbrtoc16, cx::text::c16rtomb; }
export namespace cx::filesystem { using cx::filesystem::file_timestamp, cx::filesystem::last_write_timestamp, cx::filesystem::read_modified_timestamp, cx::filesystem::write_modified_timestamp; }
export namespace cx::filesystem {
    using cx::filesystem::path_spelling, cx::filesystem::native_path_spelling;
    using cx::filesystem::lexically_normal, cx::filesystem::lexically_relative, cx::filesystem::lexically_proximate;
}
export namespace cx {
    using cx::and_then, cx::or_else, cx::transform, cx::transform_error;
    using cx::utf8_status, cx::utf8_decode_state, cx::utf8_encode_state;
    using cx::is_valid_unicode_scalar, cx::utf8_encoded_size, cx::decode_utf8_scalar, cx::encode_utf8_scalar;
    using cx::utf8_to_char32, cx::char32_to_utf8, cx::utf8_decode_finish, cx::utf8_encode_flush;
}
export {
    using ::cx_char32_t, ::cx_utf8_status, ::cx_utf8_decode_state, ::cx_utf8_encode_state;
    using ::CX_UTF8_OK, ::CX_UTF8_INVALID_SEQUENCE, ::CX_UTF8_OUTPUT_TOO_SMALL;
    using ::CX_UTF8_INCOMPLETE_SEQUENCE, ::CX_UTF8_INVALID_ARGUMENT;
    using ::cx_utf8_decode_scalar, ::cx_utf8_encode_scalar, ::cx_utf8_to_char32, ::cx_char32_to_utf8;
    using ::cx_utf8_to_char32_stream, ::cx_char32_to_utf8_stream, ::cx_utf8_decode_finish, ::cx_utf8_encode_flush;
    using ::cx_utf8_decode_state_init, ::cx_utf8_decode_state_reset, ::cx_utf8_decode_pending;
    using ::cx_utf8_encode_state_init, ::cx_utf8_encode_state_reset, ::cx_utf8_encode_pending;
    using ::cx_utf8_is_valid_scalar, ::cx_utf8_encoded_size, ::cx_utf8_count_scalars, ::cx_char32_utf8_size;
}
export namespace cx {
    using cx::utf16_status, cx::utf16_decode_state, cx::utf16_encode_state;
    using cx::is_valid_utf16_scalar, cx::is_utf16_high_surrogate, cx::is_utf16_low_surrogate, cx::is_utf16_surrogate;
    using cx::utf16_encoded_size, cx::decode_utf16_scalar, cx::encode_utf16_scalar;
    using cx::utf16_to_char32, cx::char32_to_utf16, cx::utf16_count_scalars, cx::char32_utf16_size;
    using cx::utf16_decode_finish, cx::utf16_decode_state_init, cx::utf16_decode_state_reset, cx::utf16_decode_pending;
    using cx::utf16_encode_flush, cx::utf16_encode_state_init, cx::utf16_encode_state_reset, cx::utf16_encode_pending;
}
export {
    using ::cx_char16_t, ::cx_utf16_status, ::cx_utf16_decode_state, ::cx_utf16_encode_state;
    using ::CX_UTF16_OK, ::CX_UTF16_INVALID_SEQUENCE, ::CX_UTF16_OUTPUT_TOO_SMALL;
    using ::CX_UTF16_INCOMPLETE_SEQUENCE, ::CX_UTF16_INVALID_ARGUMENT;
    using ::cx_utf16_is_valid_scalar, ::cx_utf16_is_high_surrogate, ::cx_utf16_is_low_surrogate, ::cx_utf16_is_surrogate;
    using ::cx_utf16_encoded_size, ::cx_utf16_decode_scalar, ::cx_utf16_encode_scalar;
    using ::cx_utf16_to_char32, ::cx_utf16_to_char32_stream, ::cx_char32_to_utf16, ::cx_char32_to_utf16_stream;
    using ::cx_utf16_count_scalars, ::cx_char32_utf16_size, ::cx_utf16_decode_finish, ::cx_utf16_encode_flush;
    using ::cx_utf16_decode_state_init, ::cx_utf16_decode_state_reset, ::cx_utf16_decode_pending;
    using ::cx_utf16_encode_state_init, ::cx_utf16_encode_state_reset, ::cx_utf16_encode_pending;
}
