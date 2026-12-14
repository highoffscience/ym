/**
 * @file    ymutils.h
 * @version 1.0.0
 * @author  Forrest Jablonski
 */

#pragma once

#include "ymassert.h"
#include "ymdefs.h"

#include "fmt/base.h"

#include <array>
#include <cstddef>
#include <cstdlib>
#include <compare>
#include <concepts>
#include <exception>
#include <functional>
#include <iterator>
#include <memory>
#include <memory_resource>
#include <type_traits>
#include <utility>
#include <variant>

#if (YM_CPP_STANDARD >= 23) && (YM_LITE == 0)
   #include <stacktrace>
#endif

namespace ym
{

/**
 * @brief Casts given pointer to byte pointer.
 *
 * - According to [Reference](https://en.cppreference.com/w/cpp/language/object), any object can be
 *   inspected assuming an underlying representation of bytes.
 *
 * - A reinterpret_cast will not convert a pointer of arbitrary type to another, must cast
 *   to void first. We can avoid an explicit cast to void by just accepting a void * since
 *   pointers can be implicitely cast to void.
 *
 * - U can be either const or non-const.
 *
 * @tparam To_T   -- Data type to cast to.
 * @tparam From_T -- (Deduced) data type to cast from.
 *
 * @param data_Ptr -- Pointer to object(s).
 *
 * @returns To_T (const) * -- Pointer to object(s) represented as an array of T.
 *
 * __Unit Test__
 * - @ref ym::unit::ymutils::TestSuite::Func_castPtrTo.
 *
 * @test Shall ?
 */
template <
   typename To_T,
   typename From_T>
constexpr auto * ym_castPtrTo(From_T * const data_Ptr) noexcept
{
   return static_cast<To_T *>(
      static_cast<typename std::conditional_t<
         std::is_const_v<From_T>,
            void const *,
            void *>
         >(data_Ptr));
}

/**
 * @brief Returns an iterator to the searched for element, or last
 *        if no element is found. Range must be in ascending order.
 *
 * @note Requires input range to be in lexicographic order.
 *
 * @throws std::exception -- From std::distance(). Compare_T{}() is also allowed to throw.
 *
 * @tparam Iterator_T -- Iterator type.
 * @tparam Compare_T  -- Comparator(Key, It). Key <=> *It.
 *
 * @param first   -- Beginning of range.
 * @param last    -- One past the end of the range.
 * @param Value   -- Value to find in range.
 * @param compare -- Compare function. See above.
 *
 * __Unit Test__
 * - @ref ym::unit::ymutils::TestSuite::Func_binarySearch.
 *
 * @test Shall ?
 */
template <
   typename Iterator_T,
   typename Value_T,
   typename Compare_T = std::compare_three_way>
constexpr auto ym_binarySearch(
   Iterator_T      first,
   Iterator_T      last,
   Value_T const & Value, // key
   Compare_T       compare = Compare_T{}) noexcept
requires (
   std::is_nothrow_invocable_v<Compare_T,
      Value_T /* - - - - - - - - - - - - - - - - - - - - */ const &,
      typename std::iterator_traits<Iterator_T>::value_type const &>)
{
   auto elemIt = last;
   auto mid    = last;

   while (first != last)
   { // while there are still elements unchecked

      mid = first + (std::distance(first, last) / 2);
      auto const Cmp = compare(Value, *mid);

      if (Cmp == std::weak_ordering::less)
      { // Value < *mid
         last = mid;
      }
      else if (Cmp == std::weak_ordering::greater)
      { // Value > *mid
         first = mid + 1;
      }
      else
      { // Value == *mid
         elemIt = mid;
         break;
      }
   }

   return elemIt;
}

// ----------------------------------------------------------------------------

/**
 * @brief Casts non-member pointer to an appropriately sized integral type.
 *
 * - [Reference Guide](https://en.cppreference.com/w/cpp/types/integer).
 *
 * - It is important to make sure the size of the pointer is the exact size of the
 *   type we're trying to cast too. Too small or large will lead to undefined
 *   behaviour and subtle bugs.
 *
 * - It is unrecommended to store function pointers as a pointer to void, and thus
 *   as a uint. However many compilers allow it because of the days of C, and so
 *   a reinterpret_cast is recommended instead of a static_cast if you really feel
 *   the need to. As long as the type we are casting is the same size we should be
 *   ok, but function pointers are treated differently on some architectures than
 *   data pointers. We explicitly disqualify member function pointers because they
 *   usually occupy 16 bytes. If necessary a convenience casting method similar to
 *   this one can be made and placed in the experimental block but there is no need
 *   and usually cleaner solutions exist.
 *
 * @tparam T -- Pointer type.
 *
 * __Unit Test__
 * - @ref ym::unit::ymutils::TestSuite::Class_PtrInt.
 *
 * @test Shall ?
 */
template <typename T>
requires (!std::is_member_function_pointer_v<T>)
union PtrInt_T
{
   T            * _ptr_val{nullptr};
   T          * * _ptr_ptr_val;
   std::uintptr_t _uint_val;
   std::ptrdiff_t _diff_val;
};

// ----------------------------------------------------------------------------

/**
 * @brief Convience method for std::visit. [Reference](https://en.cppreference.com/cpp/utility/variant/visit2).
 */
template <typename... Ts>
struct ym_visit_overloaded_t : Ts... { using Ts::operator()...; };

// ----------------------------------------------------------------------------

/**
 * @brief A more compact version of std::bitset.
 *
 * - This should only be if std::bitset (which uses u64), is too expensive.
 *   ie, if you only need a byte.
 *
 * @tparam T -- Underlying type.
 *
 * __Unit Test__
 * - @ref ym::unit::ymutils::TestSuite::Class_ByteBitset.
 *
 * @test Shall ?
 */
class ByteBitset
{
public:
   /// @brief Constructor.
   explicit constexpr ByteBitset(void) noexcept = default;

   /**
    * @brief True if the bit is set, false otherwise.
    *
    * @param Idx -- Desired bit position/index.
    *
    * @returns bool -- True if the requested bit is set, false otherwise.
    */
   constexpr bool test(std::size_t const Idx) const noexcept {
      return (std::to_integer<std::size_t>(_bits) & (1uz << Idx)) != 0uz;
   }

   /**
    * @brief Sets the bit to 0.
    *
    * @param Idx -- Desired bit position/index.
    */
   constexpr void clear(std::size_t const Idx) noexcept {
      _bits &= ~static_cast<std::byte>(1uz << Idx);
   }

   /**
    * @brief Flips the bit.
    *
    * @param Idx -- Desired bit position/index.
    */
   constexpr void flip(std::size_t const Idx) noexcept {
      _bits ^= static_cast<std::byte>(1uz << Idx);
   }

   /**
    * @brief Sets the bit.
    *
    * @param Idx -- Desired bit position/index.
    */
   constexpr void set(std::size_t const Idx) noexcept {
      _bits |= static_cast<std::byte>(1uz << Idx);
   }

   /**
    * @brief Sets the bit to the specified value.
    *
    * @param Idx -- Desired bit position/index.
    * @param Val -- Desired value.
    */
   constexpr void set(std::size_t const Idx, bool const Val) noexcept {
      clear(Idx);
      _bits |= (static_cast<std::byte>(Val) << Idx); // sets/clears bit
   }

   /**
    * @brief Returns a copy of the underlying data.
    *
    * @returns auto -- The underlying type used to store the bites.
    */
   constexpr auto getUnderlying(void) const noexcept { return _bits; }

private:
   std::byte _bits{0};
};

// ----------------------------------------------------------------------------



/// @{
/// @brief Convenience alias.
using str       = char const *;  // string
using strlit    = char const[]; // string literal

// TODO delete references to below
// using mutstr    = BoundPtr<char>;         // mutable string
// using optstr    = LoosePtr<char const>;   // optional string
// using optstrlit = LoosePtr<char const[]>; // optional string literal
// using optmutstr = LoosePtr<char>;         // optional mutable string
/// @}

/**
 * @brief Holds a polymorphic object that share a common base and whose sizes are all equivalent.
 *
 * @tparam Base_T -- Base class.
 * @tparam N      -- Size of derived classes.
 *
 * __Unit Test__
 * - @ref ym::unit::ymutils::TestSuite::Class_PolyRaw.
 *
 * @test Shall ?
 */
template <
   typename    Base_T,
   std::size_t MaxDerivedSize>
requires (requires(
   Base_T         const & Base,
   BoundPtr<void> const   val,
   std::size_t    const   Size_bytes) {
      { Base.cloneAt(val, Size_bytes) };
      MaxDerivedSize >= sizeof(Base_T);
   }
)
class PolyRaw
{
public:
   /**
    * @{
    * @brief Constructor.
    *    1. Constructs derived class in place.
    *    2. Copy constructor.
    *
    * @throws std::exception -- (1, 2) Derived object may throw on construction.
    *
    * @tparam Derived_T -- Type of object to store.
    * @tparam Args_T    -- Args used in construction of Derived_T.
    *
    * @param std::in_place_type_t<Derived_T> -- Dispatch type to call this overload.
    * @param args                            -- Arguments to forward in construction of derived type.
    * @param Other                           -- Source object.
    */
   template <
      typename    Derived_T,
      typename... Args_T>
   requires (
      std::is_base_of_v<Base_T, Derived_T> &&
      sizeof(Derived_T) <= MaxDerivedSize)
   explicit constexpr PolyRaw(
      std::in_place_type_t<Derived_T>,
      Args_T &&... args)
   {
      construct(std::in_place_type<Derived_T>, std::forward<Args_T>(args)...);
   }

   constexpr PolyRaw(PolyRaw<Base_T, MaxDerivedSize> const & Other) {
      *this = Other;
   }
   /// @}

   /**
    * @{
    * @brief Returns (const) base object pointer.
    *
    * @return BoundPtr -- Bound pointer to underlying object.
    */
   constexpr BoundPtr<Base_T const> operator -> (void) const noexcept {
      return {
         std::launder(
            ym_castPtrTo<Base_T const>(_buffer.data())
         ),
         ym_AssumePtrNotNull{} // _buffer guaranteed to have non-zero memory
      };
   }

   constexpr BoundPtr<Base_T> operator -> (void) noexcept {
      return std::launder(ym_castPtrTo<Base_T>(_buffer.data()));
   }
   /// @}

   /**
    * @brief Copy assignment.
    *
    * @param Other -- Source object.
    *
    * @returns auto & -- Reference to this object.
    */
   constexpr auto & operator = (PolyRaw<Base_T, MaxDerivedSize> const & Other) {
      if (this != &Other)
      { // prevent self assign
         Other->cloneAt(_buffer.data(), MaxDerivedSize);
      }
      return *this;
   }

   /**
    * @brief Constructs derived object in place.
    *
    * @throws std::exception -- From Derived_T's constructor.
    *
    * @tparam Derived_T -- Type of object to store.
    * @tparam Args_T    -- Args used in construction of Derived_T.
    *
    * @param std::in_place_type_t<Derived_T> -- Dispatch type to call this overload.
    * @param args                            -- Arguments to forward in construction of derived type.
    */
   template <
      typename    Derived_T,
      typename... Args_T>
   requires (
      std::is_base_of_v<Base_T, Derived_T> &&
      sizeof(Derived_T) <= MaxDerivedSize)
   constexpr void construct(
      std::in_place_type_t<Derived_T>,
      Args_T &&... args) {
         ::new (_buffer.data()) Derived_T(std::forward<Args_T>(args)...);
   }

private:
   alignas(std::max_align_t) std::array<std::byte, MaxDerivedSize> _buffer{};
};

} // ym

// ----------------------------------------------------------------------------

namespace fmt
{

/**
 * @brief Helper class to format ym::str types for use in the fmt library.
 */
template <>
struct formatter<ym::str> : public fmt::formatter<fmt::string_view>
{
   auto format(ym::str s, fmt::format_context & ctx_ref) const -> fmt::format_context::iterator;
};

/**
 * @brief Helper class to format ym::strlit types for use in the fmt library.
 */
template <>
struct formatter<ym::strlit> : public fmt::formatter<fmt::string_view>
{
   auto format(ym::strlit s, fmt::format_context & ctx_ref) const -> fmt::format_context::iterator;
};

/**
 * @brief Helper class to format ym::mutstr types for use in the fmt library.
 */
template <>
struct formatter<ym::mutstr> : public fmt::formatter<fmt::string_view>
{
   auto format(ym::mutstr s, fmt::format_context & ctx_ref) const -> fmt::format_context::iterator;
};

#if (YM_CPP_STANDARD >= 23) && (YM_LITE == 0)

   /**
    * @brief Helper class to format ym::mutstr types for use in the fmt library.
    */
   template <>
   struct formatter<std::stacktrace> : public fmt::formatter<fmt::string_view>
   {
      auto format(std::stacktrace s, fmt::format_context & ctx_ref) const -> fmt::format_context::iterator;
   };

#endif

} // fmt
