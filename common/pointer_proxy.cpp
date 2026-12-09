/**
 * @file    pointer_proxy.cpp
 * @version 0.2.0
 * @author  Forrest Jablonski
 *
 * bound<T>                   -- checked non-null view, raw owner (default)
 * bound<T, std::unique_ptr>  -- exclusively owning, move-only, non-null
 * bound<T, std::shared_ptr>  -- shared owning, copyable,   non-null
 * loose<T>, loose<T, Owner>  -- ...and the same, but nullable
 *
 *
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

template <typename T>
using RawOwner = T*;

template <typename Owner_T, typename = void>
struct OwnerTraits
{
   using pointer      = Owner_T; // a raw T* is its own pointer
   using element_type = std::remove_pointer_t<Owner_T>;
};

template <typename Owner_T>
struct OwnerTraits<Owner_T, std::void_t<typename Owner_T::element_type>>
{
   using element_type = typename Owner_T::element_type; // what std's nested typedef says
   using pointer      = decltype(std::to_address(std::declval<Owner_T const &>()));
};

template <typename T, template <typename> typename Owner_T = RawOwner>
class bound
{
public:
   using owner_type      = Owner_T<T>; // std::unique_ptr<T>, std::shared_ptr<T>, or T*
   using pointer         = typename OwnerTraits<owner_type>::pointer;
   using element_type    = typename OwnerTraits<owner_type>::element_type;

   explicit bound(owner_type owner) : _owner {std::move(owner)} {
      if (!_owner) { throw std::runtime_error("null"); }
   }

   bound (bound &&) = default; // TODO moving is a useful operation - but leaves the original null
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
