// SPDX-License-Identifier: Apache-2.0
module;
#include <cx/std.hpp>

export module std;

export
{
	using ::operator new, ::operator new[], ::operator delete, ::operator delete[];
}

export namespace std
{
	// core
	using std::size_t, std::ptrdiff_t, std::byte, std::to_integer, std::nullptr_t, std::max_align_t;
	using std::int8_t, std::uint8_t, std::int16_t, std::uint16_t, std::int32_t, std::uint32_t, std::int64_t;
	using std::uint64_t, std::intmax_t, std::uintmax_t, std::intptr_t, std::uintptr_t, std::numeric_limits;
	using std::initializer_list, std::strong_ordering, std::partial_ordering, std::weak_ordering;
	using std::compare_three_way;

	// arithmetic
	using std::endian, std::bit_cast, std::byteswap, std::popcount, std::countr_zero, std::countl_zero;
	using std::countr_one, std::countl_one, std::has_single_bit, std::bit_ceil, std::bit_floor, std::bit_width;
	using std::rotl, std::rotr;

	// memory
	using std::nothrow_t, std::nothrow, std::align_val_t, std::get_new_handler, std::set_new_handler;
	using std::new_handler, std::terminate_handler, std::get_terminate, std::set_terminate, std::terminate;
	using std::uncaught_exceptions, std::construct_at, std::destroy_at, std::addressof, std::to_address;
	using std::launder, std::unique_ptr, std::default_delete, std::make_unique, std::allocator;
	using std::make_unique_for_overwrite, std::make_shared_for_overwrite, std::allocator_traits, std::pointer_traits;
	using std::allocation_result, std::make_shared, std::allocate_shared, std::shared_ptr, std::weak_ptr;
	using std::enable_shared_from_this, std::get_deleter, std::owner_less, std::owner_equal, std::owner_hash;
	using std::static_pointer_cast, std::const_pointer_cast, std::reinterpret_pointer_cast;

	// containers
	using std::from_range_t, std::from_range, std::erase, std::erase_if;
	using std::array, std::get, std::to_array, std::span, std::dynamic_extent, std::as_bytes;
	using std::as_writable_bytes, std::vector, std::basic_string, std::string, std::wstring, std::u8string;
	using std::u16string, std::u32string, std::basic_string_view, std::string_view, std::wstring_view;
	using std::u8string_view, std::u16string_view, std::u32string_view, std::optional, std::nullopt;
	using std::nullopt_t, std::make_optional, std::expected, std::unexpected, std::unexpect, std::unexpect_t;
	using std::variant, std::monostate, std::variant_npos, std::variant_size, std::variant_size_v;
	using std::variant_alternative, std::variant_alternative_t, std::visit, std::holds_alternative;
	using std::get_if;

	// formatting
	using std::to_chars, std::to_chars_result, std::from_chars, std::from_chars_result, std::chars_format, std::errc;
	using std::basic_format_string, std::format_string, std::format, std::format_to, std::print, std::println;
	using std::format_to_n, std::format_to_n_result, std::formatted_size;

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

	// relative time
	using std::ratio, std::pico, std::nano, std::micro, std::milli, std::centi, std::deci;
	namespace chrono
	{
		using std::chrono::duration, std::chrono::duration_cast, std::chrono::nanoseconds;
		using std::chrono::microseconds, std::chrono::milliseconds, std::chrono::seconds;
		using std::chrono::minutes, std::chrono::hours;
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
	using std::condition_variable, std::condition_variable_any, std::notify_all_at_thread_exit;
	using std::thread, std::mutex, std::lock_guard, std::unique_lock, std::once_flag, std::call_once;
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
		using std::ranges::views::enumerate, std::ranges::views::take_while, std::ranges::views::drop_while;
		using std::ranges::views::all, std::ranges::views::filter, std::ranges::views::transform;
		using std::ranges::views::iota, std::ranges::views::take, std::ranges::views::drop;
		using std::ranges::views::reverse, std::ranges::views::single, std::ranges::views::empty;
	}

	namespace numbers
	{
		using std::numbers::pi, std::numbers::pi_v, std::numbers::e, std::numbers::e_v, std::numbers::sqrt2;
		using std::numbers::sqrt2_v, std::numbers::ln2, std::numbers::ln2_v;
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
