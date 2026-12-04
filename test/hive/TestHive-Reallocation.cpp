///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#include "TestHiveCommon.hpp"
#include <algorithm>
#include <memory>
#include <vector>


namespace Langulus::Annies
{
   extern template struct THive<Text>;
   extern template struct THive<int>;
   extern template struct THive<Any>;
   extern template struct THive<RT>;
   extern template struct THive<char>;

   extern template struct THive<Text*>;
   extern template struct THive<int*>;
   extern template struct THive<Any*>;
   extern template struct THive<RT*>;
   extern template struct THive<char*>;

   extern template struct THive<Text**>;
   extern template struct THive<int**>;
   extern template struct THive<Any**>;
   extern template struct THive<RT**>;
   extern template struct THive<char**>;

#if LANGULUS_FEATURE(MANAGED_MEMORY)
   extern template struct THive<pptr8>;
   extern template struct THive<pptr16>;
   extern template struct THive<pptr32>;
#endif
}


template<class E>
bool Hive_ReallocatedElementsEqual(auto const& actual, E const& expected) {
   if constexpr (::std::is_pointer_v<E>)
      return const_cast<E>(actual) == expected;
   else
      return actual == expected;
}

/// Check every public iteration form against the live elements and addresses.
template<class T, class ScopedE>
void Hive_CheckReallocatedIteration(
   T& hive,
   ::std::vector<::std::unique_ptr<const ScopedE>> const& elements,
   ::std::vector<TypeOf<ScopedE> const*> const& addresses,
   ::std::vector<bool> const& active,
   bool checkInsertionOrder
) {
   using E = TypeOf<ScopedE>;

   size_t expectedCount = 0;
   for (auto const isActive : active)
      expectedCount += isActive;

   REQUIRE(hive.GetCount() == expectedCount);
   const auto pageCount = static_cast<typename T::Base const&>(hive).GetCount();
   REQUIRE(pageCount <= 32);
   if (checkInsertionOrder)
      REQUIRE(pageCount == ::std::min(expectedCount, size_t {32}));
   if (expectedCount > 32)
      REQUIRE(pageCount < expectedCount);
   T const& constHive = hive;

   const auto checkOne = [&](auto const& element, size_t& iterated, ::std::vector<bool>& seen, bool reverse) {
      REQUIRE(iterated < expectedCount);

      size_t index = addresses.size();
      for (size_t i = 0; i < addresses.size(); ++i) {
         if (active[i] and Hive_ReallocatedElementsEqual<E>(element, **elements[i])) {
            index = i;
            break;
         }
      }

      REQUIRE(index < addresses.size());
      REQUIRE_FALSE(seen[index]);
      REQUIRE(Hive_ReallocatedElementsEqual<E>(element, **elements[index]));

      if (checkInsertionOrder)
         REQUIRE(index == (reverse ? expectedCount - iterated - 1 : iterated));

      if constexpr (not CT::Sparse<E>)
         REQUIRE(&element == addresses[index]);

      seen[index] = true;
      ++iterated;
   };

   const auto checkComplete = [&](::std::vector<bool> const& seen, size_t iterated) {
      REQUIRE(iterated == expectedCount);
      for (size_t i = 0; i < active.size(); ++i) {
         if (active[i])
            REQUIRE(seen[i]);
      }
   };

   {
      ::std::vector<bool> seen(active.size(), false);
      size_t iterated = 0;
      for (auto const& element : constHive)
         checkOne(element, iterated, seen, false);
      checkComplete(seen, iterated);
   }

   {
      ::std::vector<bool> seen(active.size(), false);
      size_t iterated = 0;
      for (auto it = constHive.rbegin(); it != constHive.rend(); ++it)
         checkOne(*it, iterated, seen, true);
      checkComplete(seen, iterated);
   }

   {
      ::std::vector<bool> seen(active.size(), false);
      size_t iterated = 0;
      constHive.Apply([&](auto const& handle) {
         checkOne(*handle, iterated, seen, false);
      });
      checkComplete(seen, iterated);
   }

}

template<class T, class ScopedE>
void Hive_CheckReallocatedFinds(
   T const& hive,
   ::std::vector<::std::unique_ptr<const ScopedE>> const& elements,
   ::std::vector<TypeOf<ScopedE> const*> const& addresses,
   ::std::vector<bool> const& active
) {
   for (size_t i = 0; i < elements.size(); ++i) {
      if (not active[i])
         continue;

      const auto found = hive.Find(**elements[i]);
      REQUIRE_FALSE(found.IsEmpty());
      REQUIRE(&*found == addresses[i]);
   }
}


TEST_CASE_TEMPLATE("Test THive integrity after page allocations and iteration", TestType
   // Elements are not allocated by the memory manager
   , Types<THive<Text>,   ScopedElement<Text>>
   , Types<THive<int>,    ScopedElement<int>>
   , Types<THive<Many>,   ScopedElement<Many>>
   , Types<THive<RT>,     ScopedElement<RT>>
   , Types<THive<char>,   ScopedElement<char>>

   , Types<THive<Text*>,  ScopedElement<Text*>>
   , Types<THive<int*>,   ScopedElement<int*>>
   , Types<THive<Many*>,  ScopedElement<Many*>>
   , Types<THive<RT*>,    ScopedElement<RT*>>
   , Types<THive<char*>,  ScopedElement<char*>>

   , Types<THive<Text**>, ScopedElement<Text**>>
   , Types<THive<int**>,  ScopedElement<int**>>
   , Types<THive<Many**>, ScopedElement<Many**>>
   , Types<THive<RT**>,   ScopedElement<RT**>>
   , Types<THive<char**>, ScopedElement<char**>>

   #if LANGULUS_FEATURE(MANAGED_MEMORY)
   // Elements are allocated by the memory manager
   , Types<THive<Text>,   ScopedElement<Text, true>>
   , Types<THive<int>,    ScopedElement<int, true>>
   , Types<THive<Many>,   ScopedElement<Many, true>>
   , Types<THive<RT>,     ScopedElement<RT, true>>
   , Types<THive<char>,   ScopedElement<char, true>>

   , Types<THive<Text*>,  ScopedElement<Text*, true>>
   , Types<THive<int*>,   ScopedElement<int*, true>>
   , Types<THive<Many*>,  ScopedElement<Many*, true>>
   , Types<THive<RT*>,    ScopedElement<RT*, true>>
   , Types<THive<char*>,  ScopedElement<char*, true>>

   , Types<THive<Text**>, ScopedElement<Text**, true>>
   , Types<THive<int**>,  ScopedElement<int**, true>>
   , Types<THive<Many**>, ScopedElement<Many**, true>>
   , Types<THive<RT**>,   ScopedElement<RT**, true>>
   , Types<THive<char**>, ScopedElement<char**, true>>

   // Packed pointers
   , Types<THive<pptr8>,  ScopedElementPacked<pptr8>>
   , Types<THive<pptr16>, ScopedElementPacked<pptr16>>
   , Types<THive<pptr32>, ScopedElementPacked<pptr32>>
   #endif
) {
   static MemoryState memoryState;
   using T = typename TestType::First;
   using ScopedE = typename TestType::Second;
   using E = TypeOf<ScopedE>;

   constexpr size_t ElementSize = sizeof(E);
   constexpr bool Packed = CT::Sparse<E> and ElementSize < 4;
   constexpr size_t ElementCount = not Packed ? 250 : ElementSize == 1 ? 25 : 60;

   {
      ::std::vector<::std::unique_ptr<const ScopedE>> elements;
      elements.reserve(ElementCount + 6);
      for (size_t i = 0; i < ElementCount; ++i)
         elements.emplace_back(::std::make_unique<const ScopedE>(i + 1));

      T hive;
      ::std::vector<E const*> addresses;
      ::std::vector<bool> active;
      addresses.reserve(ElementCount + 6);
      active.reserve(ElementCount + 6);

      WHEN("Elements are inserted across several page allocations") {
         for (size_t i = 0; i < ElementCount; ++i) {
            auto inserted = hive.Emplace(**elements[i]);
            REQUIRE(inserted);
            addresses.emplace_back(&*inserted);
            active.emplace_back(true);

            Hive_CheckReallocatedIteration(hive, elements, addresses, active, true);
         }

         Hive_CheckReallocatedFinds(hive, elements, addresses, active);

         THEN("Erasing and reusing slots keeps iteration and lookup consistent") {
            ::std::vector<size_t> eraseIndices {0, ElementCount - 1};
            if constexpr (ElementCount <= 32)
               eraseIndices.emplace_back(ElementCount / 2);
            else {
               eraseIndices.emplace_back(31);
               eraseIndices.emplace_back(32);
               if constexpr (ElementCount > 96)
                  eraseIndices.emplace_back(95);
               if constexpr (ElementCount > 224)
                  eraseIndices.emplace_back(224);
            }

            ::std::vector<E const*> releasedAddresses;
            for (const auto i : eraseIndices) {
               REQUIRE(hive.Erase(**elements[i]) == 1);
               if (i == 0)
                  REQUIRE_FALSE(hive.IsSlotOccupied(0));
               active[i] = false;
               releasedAddresses.emplace_back(addresses[i]);

               Hive_CheckReallocatedIteration(hive, elements, addresses, active, false);
               Hive_CheckReallocatedFinds(hive, elements, addresses, active);
            }

            for (size_t i = 0; i < eraseIndices.size(); ++i) {
               elements.emplace_back(
                  ::std::make_unique<const ScopedE>(ElementCount + i + 1)
               );

               auto inserted = hive.Emplace(**elements.back());
               REQUIRE(inserted);

               const auto address = &*inserted;
               REQUIRE(::std::find(releasedAddresses.begin(), releasedAddresses.end(), address)
                  != releasedAddresses.end());

               addresses.emplace_back(address);
               active.emplace_back(true);
               Hive_CheckReallocatedIteration(hive, elements, addresses, active, false);
               Hive_CheckReallocatedFinds(hive, elements, addresses, active);
            }
         }
      }
   }

   REQUIRE(memoryState.Assert());
   REQUIRE_FALSE(Allocator::CollectGarbage());
}

TEST_CASE("THive page ownership survives transfers and clearing") {
   (void) MetaDataOf<THive<int>>();
   MemoryState memoryState;
   REQUIRE(memoryState.Assert());

   {
      THive<int> source;
      for (int i = 0; i < 100; ++i)
         source.Emplace(i);

      THive<int> target;
      SUBCASE("Move construction") {
         THive<int> moved {Move(source)};
         target = Move(moved);
         REQUIRE(moved.IsEmpty());
         REQUIRE(moved.GetReserved() == 0);
      }
      SUBCASE("Abandon construction") {
         THive<int> moved {Absorb, Abandon(source)};
         target = Move(moved);
         REQUIRE(moved.IsEmpty());
      }
      SUBCASE("Move assignment replaces existing pages") {
         for (int i = 0; i < 100; ++i)
            target.Emplace(-i);
         target = Move(source);
      }

      REQUIRE(source.IsEmpty());
      REQUIRE(source.GetReserved() == 0);
      REQUIRE(target.GetCount() == 100);
      int expected = 99;
      for (auto it = target.rbegin(); it != target.rend(); ++it)
         REQUIRE(*it == expected--);
      REQUIRE(expected == -1);

      const auto capacity = target.GetReserved();
      target.Clear();
      REQUIRE(target.IsEmpty());
      REQUIRE(target.GetReserved() == capacity);
      for (int i = 0; i < 100; ++i)
         target.Emplace(i);
      REQUIRE(target.GetCount() == 100);
      REQUIRE(target.GetReserved() == capacity);
      target.Reset();
      REQUIRE(target.IsEmpty());
      REQUIRE(target.GetReserved() == 0);
   }

   REQUIRE(memoryState.Assert());
   REQUIRE_FALSE(Allocator::CollectGarbage());
}

TEST_CASE("THive copies and moves allocated pages") {
   THive<int> source;
   for (int i = 0; i < 100; ++i)
      source.Emplace(i);
   REQUIRE(source.Erase(5) == 1);
   REQUIRE(source.Erase(35) == 1);

   {
      THive<int> copied {Absorb, Copy(source)};
      THive<int> cloned {Absorb, Clone(source)};
      for (auto const* hive : {&copied, &cloned}) {
         REQUIRE(hive->GetCount() == 98);
         for (int i = 0; i < 100; ++i)
            REQUIRE(bool(hive->Find(i)) == (i != 5 and i != 35));
      }
   }

   source.Clear();
   const auto capacity = source.GetReserved();
   SUBCASE("Move an empty allocated hive") {
      THive<int> moved {Move(source)};
      REQUIRE(source.GetReserved() == 0);
      REQUIRE(moved.IsEmpty());
      REQUIRE(moved.GetReserved() == capacity);
      for (int i = 0; i < 100; ++i)
         moved.Emplace(i);
      REQUIRE(moved.GetCount() == 100);
      REQUIRE(moved.GetReserved() == capacity);
   }
   SUBCASE("Abandon an empty allocated hive") {
      THive<int> abandoned {Absorb, Abandon(source)};
      REQUIRE(source.IsEmpty());
      REQUIRE(source.GetReserved() == 0);
      REQUIRE(abandoned.IsEmpty());
      REQUIRE(abandoned.GetReserved() == capacity);
      for (int i = 0; i < 100; ++i)
         abandoned.Emplace(i);
      REQUIRE(abandoned.GetCount() == 100);
      REQUIRE(abandoned.GetReserved() == capacity);
   }
}

TEST_CASE("THive copies sparse multi-page values") {
   int values[100] {};
   THive<int*> source;
   for (int i = 0; i < 100; ++i) {
      values[i] = i;
      source.Emplace(&values[i]);
   }
   REQUIRE(source.Erase(&values[35]) == 1);
   THive<int*> copied {Absorb, Copy(source)};
   REQUIRE(copied.GetCount() == 99);
   for (int i = 0; i < 100; ++i)
      REQUIRE(bool(copied.Find(&values[i])) == (i != 35));
   copied.Clear();
   REQUIRE(copied.IsEmpty());
   REQUIRE(source.GetCount() == 99);
}

TEST_CASE("THive bidirectional iterators cross page boundaries and holes") {
   THive<int> hive;
   for (int i = 0; i < 100; ++i)
      hive.Emplace(i);
   for (int i : {0, 31, 32, 63, 95, 99})
      REQUIRE(hive.Erase(i) == 1);

   auto it = hive.end();
   for (int i = 99; i >= 0; --i) {
      if (i == 0 or i == 31 or i == 32 or i == 63 or i == 95 or i == 99)
         continue;
      REQUIRE(*--it == i);
   }
   REQUIRE(it == hive.begin());

   auto reverse = hive.rend();
   for (int i = 0; i < 100; ++i) {
      if (i == 0 or i == 31 or i == 32 or i == 63 or i == 95 or i == 99)
         continue;
      REQUIRE(*--reverse == i);
   }
   REQUIRE(reverse == hive.rbegin());
}

#if LANGULUS_FEATURE(MANAGED_MEMORY)
TEST_CASE("THive sparse multi-page copies retain managed references") {
   ::std::vector<::std::unique_ptr<ScopedElement<int*, true>>> elements;
   for (int i = 0; i < 100; ++i)
      elements.emplace_back(::std::make_unique<ScopedElement<int*, true>>(i));

   THive<int*> source;
   for (auto const& element : elements)
      source.Emplace(**element);
   REQUIRE(source.Erase(**elements[35]) == 1);
   for (int i = 0; i < 100; ++i)
      REQUIRE(elements[i]->entries[1]->GetUses() == (i == 35 ? 1 : 2));

   THive<int*> copied {Absorb, Copy(source)};
   REQUIRE(copied.GetCount() == 99);
   for (int i = 0; i < 100; ++i) {
      REQUIRE(bool(copied.Find(**elements[i])) == (i != 35));
      REQUIRE(elements[i]->entries[1]->GetUses() == (i == 35 ? 1 : 3));
   }

   {
      THive<int*> cloned {Absorb, Clone(source)};
      REQUIRE(cloned.GetCount() == 99);
      for (auto value : static_cast<THive<int*> const&>(cloned)) {
         REQUIRE(value);
         REQUIRE(*value >= 0);
         REQUIRE(*value < 100);
         REQUIRE(*value != 35);
         REQUIRE(value != **elements[*value]);
      }
      for (int i = 0; i < 100; ++i)
         REQUIRE(elements[i]->entries[1]->GetUses() == (i == 35 ? 1 : 3));
   }

   copied.Clear();
   for (int i = 0; i < 100; ++i)
      REQUIRE(elements[i]->entries[1]->GetUses() == (i == 35 ? 1 : 2));
   source.Clear();
   for (auto const& element : elements)
      REQUIRE(element->entries[1]->GetUses() == 1);
}
#endif
