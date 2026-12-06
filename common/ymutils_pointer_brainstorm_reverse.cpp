/**
 * @file    ymutils_pointer_brainstorm_reverse.cpp
 * @version 0.2.0
 * @author  Forrest Jablonski
 *
 * @brief   EXPERIMENTAL - the reverse investigation: instead of teaching std
 *          smart pointers to store ym pointers (ymutils_pointer_brainstorm.h),
 *          the ym pointers OWN a std smart pointer as their member. The
 *          declaration is pointee-first, owner-template-second:
 *
 *             bound<T>                   -- checked non-null view, raw owner (default)
 *             bound<T, std::unique_ptr>  -- exclusively owning, move-only, non-null
 *             bound<T, std::shared_ptr>  -- shared owning, copyable,   non-null
 *             loose<T>, loose<T, Owner>  -- ...and the same, but nullable
 *
 *          so the TYPE READS THE WAY THE SENTENCE DOES: bound<int, std::unique_ptr>
 *          is "an int, exclusively owned". The owner parameter is a TEMPLATE
 *          (std::unique_ptr is a template, not a type, so a plain typename
 *          parameter could never accept it), defaulted to RawOwner - the raw
 *          pointer - which is what makes the bare spelling bound<T> the checked,
 *          non-owning view, exactly matching the ym family's bound<T>. That
 *          default is load-bearing for unwrap() too: the single read door
 *          returns bound<element_type>, no owner spelling needed.
 *
 *          The member IS a real std smart pointer - Owner_T<T> instantiated
 *          (that is "our own fancy pointer under the hood": one owner-wide of
 *          storage, dereference projected through the member). The wrapper
 *          holds it BY VALUE, so the smart pointer's ownership semantics are
 *          inherited for free - every special member is `= default` and
 *          forwards to the member. Defaulted but impossible copies are
 *          implicitly deleted: bound<T, std::unique_ptr> is move-only
 *          automatically, bound<T, std::shared_ptr> copies-and-shares
 *          automatically. No concepts, no trait plumbing, nothing to maintain
 *          when a new std owner shows up. (Template-template matching against
 *          owners whose extra parameters carry defaults - unique_ptr's deleter
 *          - is C++17 or newer; the project builds at C++23.)
 *
 *          ALIGNMENT WITH STD: every spelling carries the typedef set std
 *          smart pointers carry - pointer, element_type, difference_type,
 *          rebind, pointer_to - derived from the CONCRETE owner's own nested
 *          typedefs (OwnerTraits below, the promoted end-of-file sketch: a
 *          raw T* has no nested typedefs and falls back to itself / its
 *          pointee). A bound<T, std::unique_ptr>::pointer is therefore int*,
 *          the same thing std::unique_ptr<int>::pointer says, and
 *          std::pointer_traits recognizes the wrappers without help.
 *
 *          Null discipline mirrors the ym family, with one honest amendment:
 *          std's move semantics legally empty the internal owner (a moved-from
 *          unique_ptr is null), and no invariant can survive that. So instead
 *          of pretending, access is CHECKED THROUGH: bound guarantees non-null
 *          at construction, but every read still asks the member - a read
 *          through a moved-from or released owner is a thrown error, never UB.
 *          loose adds the second null dimension (maybe-no-owner) and the usual
 *          single read door: unwrap() into bound<element_type>.
 */

#include <cstdio>
#include <exception>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace
{

/// @brief Thrown when a null owner tries to become a bound one, or is read.
struct NullPtrError : std::runtime_error
{
   NullPtrError(void) : std::runtime_error("owner holds null") { }
};

/**
 * @brief The default owner template: the raw pointer itself. Makes the bare
 *        spellings bound<T> / loose<T> the non-owning views - the owner a
 *        view HAS is the pointer it shows.
 */
template <typename T>
using RawOwner = T*;

/**
 * @brief Reads the smart-pointer typedefs back out of a concrete owner type,
 *        with the fallback the raw pointer needs - and note std::pointer_traits'
 *        primary is NOT the same convention: its ::pointer is the pointer type
 *        ITSELF, while what a smart pointer's own typedefs show is the raw
 *        handle. The detection key is ::element_type (both unique_ptr and
 *        shared_ptr still carry it; C++20 stripped shared_ptr of the rest of
 *        its typedefs, ::pointer included). The handle itself is whatever the
 *        owner resolves TO under std::to_address - the raw pointer, for every
 *        owner we can spell here. This is the old end-of-file sketch, promoted
 *        into the classes: pointer == the raw handle, element_type == the
 *        pointee, for ALL THREE owner spellings.
 */
/// @cond INTERNAL
template <typename Owner_T, typename = void>
struct OwnerTraits
{
   using pointer      = Owner_T;                             // a raw T* is its own pointer
   using element_type = std::remove_pointer_t<Owner_T>;
};

template <typename Owner_T>
struct OwnerTraits<Owner_T, std::void_t<typename Owner_T::element_type>>
{
   using element_type = typename Owner_T::element_type;      // what std's nested typedef says
   using pointer      = decltype(std::to_address(std::declval<Owner_T const &>()));
};
/// @endcond

/**
 * @brief Non-null owner of an owner. Ownership semantics flow in from the
 *        instantiated member Owner_T<T> via the defaulted special members;
 *        the typedef set flows in from the member's own nested typedefs.
 *
 * @tparam T       -- The pointee, spelled FIRST: bound<int, std::unique_ptr>.
 * @tparam Owner_T -- Owner template; instantiated as Owner_T<T>. Defaults to
 *                    the raw pointer, so bound<T> is the checked view.
 */
template <typename T, template <typename> typename Owner_T = RawOwner>
class bound
{
public:
   using owner_type      = Owner_T<T>;     // std::unique_ptr<T>, std::shared_ptr<T>, or T*
   using pointer         = typename OwnerTraits<owner_type>::pointer;
   using element_type    = typename OwnerTraits<owner_type>::element_type;
   using difference_type = std::ptrdiff_t; // spell it: pointer_traits specializations must, and so must we

   template <typename U>
   using rebind = bound<U, Owner_T>;       // the same ownership, a different pointee

   /// @brief Moves the owner in and guarantees it holds a target.
   /// @throws NullPtrError -- If the incoming owner is empty.
   explicit bound(owner_type owner) : _owner {std::move(owner)} {
      if (!_owner) { throw NullPtrError{}; }
   }

   /// @brief Ownership forwards to the member - move-only owners keep this
   ///        wrapper move-only, copyable owners make it copyable. No concepts:
   ///        a defaulted copy of a move-only member is simply deleted.
   bound (bound &&) = default;
   bound (bound const &) = default;
   bound & operator = (bound &&) = default;
   bound & operator = (bound const &) = default;
   ~bound (void) = default;

   /// @{
   /// @brief Checked-through dereference (see header: moves can legally empty
   ///        the member, so reads verify it).
   /// @throws NullPtrError -- If the member was emptied by a move/release.
   element_type & operator * (void) const { require(); return *_owner; }
   element_type * operator -> (void) const { return require(); }
   /// @}

   /// @brief The usual single read door to the raw target: checked, non-owning.
   ///        The raw-owner default is what makes this spelling so short -
   ///        the view's owner IS the raw pointer.
   /// @throws NullPtrError -- If the member was emptied by a move/release.
   bound<element_type> unwrap (void) const { return bound<element_type>(require()); }

   /// @brief Hands the owner itself back to the caller. Leaves this wrapper
   ///        reading as empty (every later read throws) - release is terminal.
   owner_type release (void) { return std::move(_owner); }

   /// @brief pointer_traits conformance: the raw handle of a live target.
   static pointer pointer_to (element_type & r) noexcept { return std::addressof(r); }

   explicit operator bool (void) const noexcept { return static_cast<bool>(_owner); }

private:
   /// @brief Ask the member, never assume. to_address() unifies raw and smart.
   element_type * require (void) const {
      if (!_owner) { throw NullPtrError{}; }
      return std::to_address(_owner);
   }

   owner_type _owner;
};

/**
 * @brief Nullable owner of an owner. Same ownership inheritance, same typedef
 *        set, plus the maybe-empty handle state.
 *
 * @tparam T       -- The pointee, spelled FIRST.
 * @tparam Owner_T -- Owner template; defaults to the raw pointer.
 */
template <typename T, template <typename> typename Owner_T = RawOwner>
class loose
{
public:
   using owner_type      = Owner_T<T>;
   using pointer         = typename OwnerTraits<owner_type>::pointer;
   using element_type    = typename OwnerTraits<owner_type>::element_type;
   using difference_type = std::ptrdiff_t;

   template <typename U>
   using rebind = loose<U, Owner_T>;

   /// @brief Empty owner, or move one in without requiring a target.
   loose (void) = default;
   explicit loose(owner_type owner) : _owner {std::move(owner)} { }

   loose (loose &&) = default;
   loose (loose const &) = default;
   loose & operator = (loose &&) = default;
   loose & operator = (loose const &) = default;
   ~loose (void) = default;

   /// @{
   /// @brief Checked dereference - std smart pointer ergonomics, ym error
   ///        discipline: empty is a reported error, not UB.
   /// @throws NullPtrError -- If empty (no owner, or owner holds null).
   element_type & operator * (void) const { require(); return *_owner; }
   element_type * operator -> (void) const { return require(); }
   /// @}

   /// @brief The single unchecked-free read door.
   /// @throws NullPtrError -- If empty.
   bound<element_type> unwrap (void) const { return bound<element_type>(require()); }

   /// @brief Hands the owner itself back to the caller (terminal, as in bound).
   owner_type release (void) { return std::move(_owner); }

   static pointer pointer_to (element_type & r) noexcept { return std::addressof(r); }

   explicit operator bool (void) const noexcept { return static_cast<bool>(_owner); }

private:
   element_type * require (void) const {
      if (!_owner) { throw NullPtrError{}; }
      return std::to_address(_owner);
   }

   owner_type _owner {};
};

struct Sensor
{
   int _id;

   explicit Sensor(int id) : _id {id} { }

   int id(void) const { return _id; }
};

} // namespace

int main(void)
{
   // 0) The raw default: the bare spelling is the checked non-null view, and
   //    the typedef set reads exactly like std's for a plain pointer. (These
   //    are the sketch's static_asserts, re-spelled for the new declaration.)
   int value = 42;
   bound<int> view {&value};
   static_assert(std::is_same_v<bound<int>::owner_type,      int *>); // defaulted: raw
   static_assert(std::is_same_v<bound<int>::element_type,     int  >);
   static_assert(std::is_same_v<bound<int>::pointer,          int *>);
   static_assert(sizeof(bound<int>) == sizeof(int *));                // one pointer
   std::printf("raw default:         view=%d\n", *view);

   try
   {
      bound<int> refusedNull {nullptr}; // non-null invariant at the door
      (void)refusedNull;
      std::printf("UNREACHABLE: null became bound\n");
      return 1;
   }
   catch (NullPtrError const &)
   {
      std::printf("null raw view:       refused, as designed\n");
   }

   // 1) Exclusive: naming unique_ptr as the owner makes the wrapper exclusive
   //    and move-only - and the typedefs agree with unique_ptr's own.
   using ExclusiveBound = bound<Sensor, std::unique_ptr>;
   ExclusiveBound exclusive {std::make_unique<Sensor>(7)};

   static_assert(std::is_same_v<ExclusiveBound::owner_type,   std::unique_ptr<Sensor>>); // the sketch's underlying_t
   static_assert(std::is_same_v<ExclusiveBound::element_type, Sensor>);
   static_assert(std::is_same_v<ExclusiveBound::pointer,      Sensor *>); // == std::unique_ptr<Sensor>::pointer
   static_assert(!std::is_copy_constructible_v<ExclusiveBound>);           // inherited: move-only
   static_assert( std::is_move_constructible_v<ExclusiveBound>);
   static_assert(sizeof(ExclusiveBound) == sizeof(std::unique_ptr<Sensor>)); // one pointer

   std::printf("unique_ptr owner:    id=%d\n", exclusive->id());

   try
   {
      ExclusiveBound refused {std::unique_ptr<Sensor>{}}; // empty owner in -> refused
      (void)refused;
      std::printf("UNREACHABLE: empty owner became bound\n");
      return 1;
   }
   catch (NullPtrError const &)
   {
      std::printf("null construction:   refused, as designed\n");
   }

   // 2) Shared: naming shared_ptr as the owner makes the wrapper copyable and
   //    sharing.
   using SharedBound = bound<Sensor, std::shared_ptr>;
   SharedBound shared {std::make_shared<Sensor>(8)};
   SharedBound twin = shared; // copies the OWNER, not the Sensor - one target, two owners

   static_assert(std::is_copy_constructible_v<SharedBound>);          // inherited: shared
   std::printf("shared_ptr owner:    twin sees id=%d\n", twin->id());

   // release() retires the wrapper - note the sequencing: read BEFORE releasing
   // (in one expression, argument evaluation order would be unspecified).
   unsigned long const owners = twin.release().use_count();           // released co-owner still counts: 2
   std::printf("after release():     shared still id=%d, owners=%lu\n", shared->id(), owners);

   // 3) Nullable shared owner: same semantics, minus the non-null invariant.
   loose<Sensor, std::shared_ptr> maybe {std::make_shared<Sensor>(9)};
   std::printf("loose shared owner:  holds=%d via-unwrap id=%d\n",
               (int)static_cast<bool>(maybe),
               maybe.unwrap()->id());

   loose<Sensor, std::unique_ptr> nothing; // move-only handle, empty
   static_assert(!std::is_copy_constructible_v<decltype(nothing)>);
   try
   {
      auto view2 = nothing.unwrap(); // empty -> throws
      (void)view2;
      std::printf("UNREACHABLE: unwrapped empty loose\n");
      return 1;
   }
   catch (NullPtrError const &)
   {
      std::printf("empty loose:         unwrap threw, as designed\n");
   }

   // 4) The checked-through amendment: a moved-from bound is an empty member,
   //    and reads REPORT it instead of invoking UB.
   ExclusiveBound heir = std::move(exclusive);
   std::printf("after move:          heir id=%d, old holder reads=", heir->id());
   try
   {
      (void)exclusive->id();
      std::printf("NO (UNREACHABLE)\n");
      return 1;
   }
   catch (NullPtrError const &)
   {
      std::printf("THROW\n");
   }

   // 5) The alignment pay-off: std::pointer_traits speaks the wrappers natively
   //    (its ::pointer is the wrapper itself - the convention every std smart
   //    pointer follows), and rebind/pointer_to round-trip.
   static_assert(std::is_same_v<std::pointer_traits<SharedBound>::pointer,      SharedBound>);
   static_assert(std::is_same_v<std::pointer_traits<SharedBound>::element_type, Sensor>);
   static_assert(std::is_same_v<std::pointer_traits<SharedBound>::difference_type, std::ptrdiff_t>);
   static_assert(std::is_same_v<ExclusiveBound::rebind<double>, bound<double, std::unique_ptr>>);

   Sensor sensie {8};
   ExclusiveBound::pointer raw = ExclusiveBound::pointer_to(sensie); // the raw handle, std-style
   std::printf("pointer_traits:      rebind ok, pointer_to sees id=%d\n", raw->id());

   return 0;
}

// #include <cassert>
// #include <iostream>
// #include <memory>

// template<typename T>
// class bound
// {
// private:

//    std::unique_ptr<T> _ptr;

// public:

//    class pointer_proxy
//    {
//    private:

//       std::unique_ptr<T>& _ptr;

//    public:

//       explicit pointer_proxy(std::unique_ptr<T>& ptr)
//          : _ptr(ptr)
//       {}

//       void reset(T* ptr)
//       {
//          assert(ptr != nullptr);
//          _ptr.reset(ptr);
//       }

//       T* get() const noexcept
//       {
//          return _ptr.get();
//       }
//    };

//    explicit bound(T* ptr)
//       : _ptr(ptr)
//    {
//       assert(ptr != nullptr);
//    }

//    T* operator->() noexcept
//    {
//       return _ptr.get();
//    }

//    pointer_proxy operator*() noexcept
//    {
//       return pointer_proxy(_ptr);
//    }
// };

// struct Point
// {
//    int x = 0;
//    int y = 0;

//    void print() const
//    {
//       std::cout << "Point(" << x << ", " << y << ")\n";
//    }
// };

// int main()
// {
//    bound<Point> point(new Point{10, 20});

//    point->print();

//    std::cout << "Address: " << (*point).get() << '\n';

//    (*point).reset(new Point{30, 40});

//    point->print();

//    point->release(); // won't compile...good!

//    (*point).release(); // won't compile...good!

//    return 0;
// }
