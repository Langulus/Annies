///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#include "TestMapCommon.hpp"
#include <memory>
#include <vector>

namespace Langulus::Annies  
{
   // Reuses definitions from TestMap-Empty.cpp. Reduces compile time.  
   extern template struct TMap<Text,   Text>;
   extern template struct TMap<int,    int>;
   extern template struct TMap<Any,    Any>;
   extern template struct TMap<RT,     RT>;
   extern template struct TMap<char,   char>;

   extern template struct TMap<Text*,  Text*>;
   extern template struct TMap<int*,   int*>;
   extern template struct TMap<Any*,   Any*>;
   extern template struct TMap<RT*,    RT*>;
   extern template struct TMap<char*,  char*>;

   extern template struct TMap<Text**, Text**>;
   extern template struct TMap<int**,  int**>;
   extern template struct TMap<Any**,  Any**>;
   extern template struct TMap<RT**,   RT**>;
   extern template struct TMap<char**, char**>;

#if LANGULUS_FEATURE(MANAGED_MEMORY)
   extern template struct TMap<pptr8,  pptr8>;
   extern template struct TMap<pptr16, pptr16>;
   extern template struct TMap<pptr32, pptr32>;
#endif
}

namespace
{
   struct FooterTestProvider {
      using CTTI_Component = Yup;
      using StackProvider = Values<0>;
      using StackRequest = uint8_t;
      static constexpr int ComponentPrecedence = 0;
   };

   struct FooterTestFirst {
      using CTTI_Component = Yup;
      using HeapRequest = Com::PerDimension<Com::PerElement<Com::PerIndirection<uint8_t>>>;
      using Id = Values<0>;
      static constexpr int ComponentPrecedence = 0;
   };

   struct FooterTestOtherDimension {
      using CTTI_Component = Yup;
      using HeapRequest = Com::PerDimension<Com::PerElement<uint32_t>>;
      using Id = Values<1>;
      static constexpr int ComponentPrecedence = 0;
   };

   struct FooterTestSecond {
      using CTTI_Component = Yup;
      using HeapRequest = Com::PerDimension<Com::PerElement<uint16_t, 2>>;
      using Id = Values<0>;
      static constexpr int ComponentPrecedence = 0;
   };

   struct FooterTestLast {
      using CTTI_Component = Yup;
      using HeapRequest = Com::PerDimension<Com::PerElement<uint8_t>>;
      using Id = Values<0>;
      static constexpr int ComponentPrecedence = 0;
   };

   struct FooterTestNested {
      using CTTI_Component = Yup;
      using Subcomponents = Types<FooterTestOtherDimension, FooterTestSecond>;
   };

   struct FooterTestGroup {
      using CTTI_Component = Yup;
      using Subcomponents = Types<FooterTestFirst, FooterTestNested, FooterTestOtherDimension>;
   };

   struct FooterTestContainer : Com::Container<FooterTestProvider, FooterTestGroup, FooterTestLast> {
      using Com::Container<FooterTestProvider, FooterTestGroup, FooterTestLast>::GetHeapFooterOffset;
   };
}

TEST_CASE("Local footer offsets traverse nested components") {
   constexpr auto first = FooterTestContainer::GetHeapFooterOffset<FooterTestFirst, 0>(8, 3);
   constexpr auto second = FooterTestContainer::GetHeapFooterOffset<FooterTestSecond, 0>(8, 3);
   constexpr auto last = FooterTestContainer::GetHeapFooterOffset<FooterTestLast, 0>(8, 3);

   CHECK(first == 0);
   CHECK(second == 8 * 3 * sizeof(uint8_t));
   CHECK(last == second + 4 * sizeof(uint16_t));
}


/// Many distinct scoped keys and values. Scoped elements aren't movable, so  
/// they are kept by pointer, and must outlive any map that refers to them.   
template<class SK, class SV>
struct ScopedPairs {
   ::std::vector<::std::unique_ptr<const SK>> keys;
   ::std::vector<::std::unique_ptr<const SV>> vals;

   explicit ScopedPairs(int count) {
      keys.reserve(count);
      vals.reserve(count);
      for (int i = 0; i < count; ++i) {
         keys.emplace_back(::std::make_unique<const SK>(i + 1));
         vals.emplace_back(::std::make_unique<const SV>(i + 1001));
      }
   }
};

/// Sparse elements must carry the same allocation entries they were         
/// inserted with, no matter how many times the map moved its memory         
template<class E, class S>
void Map_CheckReallocatedEntries(auto const* entries, S const& scoped) {
   REQUIRE(entries != nullptr);
   for (size_t k = 0; k < IndirectsOf<E>; ++k) {
      #if LANGULUS_FEATURE(MANAGED_MEMORY)
         REQUIRE(entries[k] == scoped.entries[k + 1]);
      #else
         REQUIRE(entries[k] == nullptr);
      #endif
   }
}

/// Moving elements to a new allocation must neither add nor drop references 
///   @param holders the number of map allocations that contain the element  
template<class E, class S>
void Map_CheckReallocatedReferences(S const& scoped, int holders) {
   if constexpr (CT::Referenced<Decay<E>>)
      REQUIRE(DenseCast(*scoped).GetReferences() == (CT::Sparse<E> ? 1 + holders : 1));
}

/// Check that a map handle (as returned by Find/Merge) holds key and value   
template<CT::Container T>
void Map_CheckHandlePair(auto const& handle, auto const& key, auto const& val) {
   REQUIRE_FALSE(handle.IsEmpty());
   if constexpr (CT::TypeErased<T>) {
      REQUIRE(handle.GetKeyHandle().CompareOneEqual(key));
      REQUIRE(handle.GetValHandle().CompareOneEqual(val));
   }
   else {
      REQUIRE(handle.GetKey() == key);
      REQUIRE(handle.GetVal() == val);
   }
}

/// Const maps return sparse elements as pointers to const, so cast them back 
/// to the exact contained type, to search the same way they were inserted   
template<class E, class T>
decltype(auto) Map_AsContained(T&& element) {
   if constexpr (::std::is_pointer_v<E>)
      return const_cast<E>(element);
   else if constexpr (::std::is_lvalue_reference_v<T>)
      return (element);
   else {
      auto copy = ::std::move(element);
      return copy;
   }
}

/// Verify that pairs [from, to) are all reachable through the hash table,    
/// still hold the inserted keys/values, and kept their entries/references    
///   @param holdersOf returns the number of map allocations holding pair #i  
template<CT::Container T, class SK, class SV>
void Map_CheckIntegrity(T const& map, ScopedPairs<SK, SV> const& pairs, size_t from, size_t to, auto&& holdersOf) {
   using E1 = TypeOf<SK>;
   using E2 = TypeOf<SV>;

   const size_t reserved = map.GetReserved();
   CAPTURE(reserved);
   REQUIRE(reserved >= map.GetCount());

   for (size_t i = from; i < to; ++i) {
      CAPTURE(i);
      auto& key = *pairs.keys[i];
      auto& val = *pairs.vals[i];

      const auto found = map.Find(*key);
      Map_CheckHandlePair<T>(found, *key, *val);

      if constexpr (CT::Sparse<E1>)
         Map_CheckReallocatedEntries<E1>(found.GetKeyHandle().GetEntries(), key);
      if constexpr (CT::Sparse<E2>)
         Map_CheckReallocatedEntries<E2>(found.GetValHandle().GetEntries(), val);

      Map_CheckReallocatedReferences<E1>(key, holdersOf(i));
      Map_CheckReallocatedReferences<E2>(val, holdersOf(i));
   }

   // Indices are logical for hash tables (n-th occupied slot). Pairs   
   // accessed that way must match what the hash table finds, so keys,  
   // values and entries didn't go out of sync while being moved        
   const auto count = map.GetCount();
   for (unsigned n = 0; n < count; ++n) {
      CAPTURE(n);
      decltype(auto) key = Map_AsContained<E1>(map.template KeyAsAt<E1>(n));
      decltype(auto) val = Map_AsContained<E2>(map.template ValAsAt<E2>(n));
      const auto found = map.Find(key);
      Map_CheckHandlePair<T>(found, key, val);

      if constexpr (CT::Sparse<E1>)
         REQUIRE(found.GetKeyHandle().GetEntries() == map.GetKeyEntriesAt(n));
      if constexpr (CT::Sparse<E2>)
         REQUIRE(found.GetValHandle().GetEntries() == map.GetValEntriesAt(n));
   }

   // All keys are distinct and were found in distinct slots, so the    
   // iteration must visit exactly those slots - no more, no less       
   size_t iterated = 0;
   for (auto& it : map) {
      (void) it;
      ++iterated;
   }
   REQUIRE(iterated == count);
}

/// Merge pairs [from, to) one by one, and verify the integrity of all pairs  
/// inserted so far, every time the reserve changes                           
///   @return the number of times the reserve changed                         
template<CT::Container T, class SK, class SV>
size_t Map_FillAndCheck(T& map, ScopedPairs<SK, SV> const& pairs, size_t from, size_t to, auto&& holdersOf) {
   size_t reserveChanges = 0;
   for (size_t i = from; i < to; ++i) {
      CAPTURE(i);
      auto& key = *pairs.keys[i];
      auto& val = *pairs.vals[i];
      const auto reserved = map.GetReserved();
      CAPTURE(reserved);

      // The returned handle must point inside the possibly new memory  
      Map_CheckHandlePair<T>(map.Merge(*key, *val), *key, *val);

      REQUIRE(map.GetCount() == i + 1);
      REQUIRE(map.GetUses() == 1);

      if (map.GetReserved() != reserved) {
         ++reserveChanges;
         Map_CheckIntegrity(map, pairs, 0, i + 1, holdersOf);
      }
   }
   return reserveChanges;
}


TEST_CASE_TEMPLATE("Test Map/TMap integrity after reallocations", TestType
   // Elements are not allocated by the memory manager                  
   , Types<Map, ScopedElement<Text>,    ScopedElement<Text>>
   , Types<Map, ScopedElement<int>,     ScopedElement<int>>
   , Types<Map, ScopedElement<Any>,     ScopedElement<Any>>
   , Types<Map, ScopedElement<RT>,      ScopedElement<RT>>
   , Types<Map, ScopedElement<char>,    ScopedElement<char>>

   , Types<Map, ScopedElement<Text*>,   ScopedElement<Text*>>
   , Types<Map, ScopedElement<int*>,    ScopedElement<int*>>
   , Types<Map, ScopedElement<Any*>,    ScopedElement<Any*>>
   , Types<Map, ScopedElement<RT*>,     ScopedElement<RT*>>
   , Types<Map, ScopedElement<char*>,   ScopedElement<char*>>

   , Types<Map, ScopedElement<Text**>,  ScopedElement<Text**>>
   , Types<Map, ScopedElement<int**>,   ScopedElement<int**>>
   , Types<Map, ScopedElement<Any**>,   ScopedElement<Any**>>
   , Types<Map, ScopedElement<RT**>,    ScopedElement<RT**>>
   , Types<Map, ScopedElement<char**>,  ScopedElement<char**>>

   , Types<TMap<Text,   Text>,   ScopedElement<Text>,    ScopedElement<Text>>
   , Types<TMap<int,    int>,    ScopedElement<int>,     ScopedElement<int>>
   , Types<TMap<Any,    Any>,    ScopedElement<Any>,     ScopedElement<Any>>
   , Types<TMap<RT,     RT>,     ScopedElement<RT>,      ScopedElement<RT>>
   , Types<TMap<char,   char>,   ScopedElement<char>,    ScopedElement<char>>

   , Types<TMap<Text*,  Text*>,  ScopedElement<Text*>,   ScopedElement<Text*>>
   , Types<TMap<int*,   int*>,   ScopedElement<int*>,    ScopedElement<int*>>
   , Types<TMap<Any*,   Any*>,   ScopedElement<Any*>,    ScopedElement<Any*>>
   , Types<TMap<RT*,    RT*>,    ScopedElement<RT*>,     ScopedElement<RT*>>
   , Types<TMap<char*,  char*>,  ScopedElement<char*>,   ScopedElement<char*>>

   , Types<TMap<Text**, Text**>, ScopedElement<Text**>,  ScopedElement<Text**>>
   , Types<TMap<int**,  int**>,  ScopedElement<int**>,   ScopedElement<int**>>
   , Types<TMap<Any**,  Any**>,  ScopedElement<Any**>,   ScopedElement<Any**>>
   , Types<TMap<RT**,   RT**>,   ScopedElement<RT**>,    ScopedElement<RT**>>
   , Types<TMap<char**, char**>, ScopedElement<char**>,  ScopedElement<char**>>

   #if LANGULUS_FEATURE(MANAGED_MEMORY)
   // Elements are allocated by the memory manager                      
   , Types<Map, ScopedElement<Text, true>,    ScopedElement<Text, true>>
   , Types<Map, ScopedElement<int,  true>,    ScopedElement<int,  true>>
   , Types<Map, ScopedElement<Any,  true>,    ScopedElement<Any,  true>>
   , Types<Map, ScopedElement<RT,   true>,    ScopedElement<RT,   true>>
   , Types<Map, ScopedElement<char, true>,    ScopedElement<char, true>>

   , Types<Map, ScopedElement<Text*, true>,   ScopedElement<Text*, true>>
   , Types<Map, ScopedElement<int*,  true>,   ScopedElement<int*,  true>>
   , Types<Map, ScopedElement<Any*,  true>,   ScopedElement<Any*,  true>>
   , Types<Map, ScopedElement<RT*,   true>,   ScopedElement<RT*,   true>>
   , Types<Map, ScopedElement<char*, true>,   ScopedElement<char*, true>>

   , Types<Map, ScopedElement<Text**, true>,  ScopedElement<Text**, true>>
   , Types<Map, ScopedElement<int**,  true>,  ScopedElement<int**,  true>>
   , Types<Map, ScopedElement<Any**,  true>,  ScopedElement<Any**,  true>>
   , Types<Map, ScopedElement<RT**,   true>,  ScopedElement<RT**,   true>>
   , Types<Map, ScopedElement<char**, true>,  ScopedElement<char**, true>>

   , Types<TMap<Text,   Text>,   ScopedElement<Text, true>,    ScopedElement<Text, true>>
   , Types<TMap<int,    int>,    ScopedElement<int,  true>,    ScopedElement<int,  true>>
   , Types<TMap<Any,    Any>,    ScopedElement<Any,  true>,    ScopedElement<Any,  true>>
   , Types<TMap<RT,     RT>,     ScopedElement<RT,   true>,    ScopedElement<RT,   true>>
   , Types<TMap<char,   char>,   ScopedElement<char, true>,    ScopedElement<char, true>>

   , Types<TMap<Text*,  Text*>,  ScopedElement<Text*, true>,   ScopedElement<Text*, true>>
   , Types<TMap<int*,   int*>,   ScopedElement<int*,  true>,   ScopedElement<int*,  true>>
   , Types<TMap<Any*,   Any*>,   ScopedElement<Any*,  true>,   ScopedElement<Any*,  true>>
   , Types<TMap<RT*,    RT*>,    ScopedElement<RT*,   true>,   ScopedElement<RT*,   true>>
   , Types<TMap<char*,  char*>,  ScopedElement<char*, true>,   ScopedElement<char*, true>>

   , Types<TMap<Text**, Text**>, ScopedElement<Text**, true>,  ScopedElement<Text**, true>>
   , Types<TMap<int**,  int**>,  ScopedElement<int**,  true>,  ScopedElement<int**,  true>>
   , Types<TMap<Any**,  Any**>,  ScopedElement<Any**,  true>,  ScopedElement<Any**,  true>>
   , Types<TMap<RT**,   RT**>,   ScopedElement<RT**,   true>,  ScopedElement<RT**,   true>>
   , Types<TMap<char**, char**>, ScopedElement<char**, true>,  ScopedElement<char**, true>>

   // Packed pointers                                                   
   , Types<Map, ScopedElementPacked<pptr8>,   ScopedElementPacked<pptr8>>
   , Types<Map, ScopedElementPacked<pptr16>,  ScopedElementPacked<pptr16>>
   , Types<Map, ScopedElementPacked<pptr32>,  ScopedElementPacked<pptr32>>

   , Types<TMap<pptr8,  pptr8>,  ScopedElementPacked<pptr8>,   ScopedElementPacked<pptr8>>
   , Types<TMap<pptr16, pptr16>, ScopedElementPacked<pptr16>,  ScopedElementPacked<pptr16>>
   , Types<TMap<pptr32, pptr32>, ScopedElementPacked<pptr32>,  ScopedElementPacked<pptr32>>
   #endif
) {
   static MemoryState memoryState;
   using T = typename TestType::First;
   using ScopedE1 = typename TestType::template At<1>;
   using ScopedE2 = typename TestType::template At<2>;
   static_assert(ScopedE1::Managed == ScopedE2::Managed);

   // Char keys have only 256 distinct values, so 250 pairs are used to 
   // cascade the hash tables through reserves 8, 24, 56, 120, 248, 504.
   // Packed pointers have a limited budget of pools and entries, so    
   // fewer pairs are used for them: 60 for 16-bit (reserves up to 120),
   // and 25 for 8-bit ones (reserves up to 56)                         
   constexpr size_t ElementSize = sizeof(TypeOf<ScopedE1>);
   constexpr bool   Packed = CT::Sparse<TypeOf<ScopedE1>> and ElementSize < 4;
   constexpr int PairCount = not Packed ? 250 : ElementSize == 1 ? 25 : 60;
   constexpr int HalfCount = PairCount / 2;

   GIVEN("Many distinct keys and values") {
      const ScopedPairs<ScopedE1, ScopedE2> pairs {PairCount};

      WHEN("Merged one by one into a map, causing several reallocations") {
         T map;
         const auto holdersOf = [](size_t) { return 1; };

         const auto reserveChanges = Map_FillAndCheck(map, pairs, 0, PairCount, holdersOf);
         REQUIRE(reserveChanges >= 3);
         REQUIRE(map.GetCount() == PairCount);
         Map_CheckIntegrity(map, pairs, 0, PairCount, holdersOf);

         THEN("Merging existing keys again neither duplicates nor overwrites them") {
            for (int i = 0; i < PairCount; ++i)
               map.Merge(**pairs.keys[i], **pairs.vals[(i + 1) % PairCount]);

            REQUIRE(map.GetCount() == PairCount);
            Map_CheckIntegrity(map, pairs, 0, PairCount, holdersOf);
         }
      }

      WHEN("Merged into a map that gets shared halfway, so it branches out while growing") {
         T map;
         Map_FillAndCheck(map, pairs, 0, HalfCount, [](size_t) { return 1; });

         const T snapshot = map;
         REQUIRE(map.GetUses() == 2);
         REQUIRE(snapshot.GetUses() == 2);

         // The first half is now held by both the snapshot's and the   
         // branched-out allocation, the second half only by the latter 
         const auto holdersOf = [](size_t i) { return i < HalfCount ? 2 : 1; };
         Map_FillAndCheck(map, pairs, HalfCount, PairCount, holdersOf);

         REQUIRE(map.GetAllocation() != snapshot.GetAllocation());
         REQUIRE(map.GetUses() == 1);
         REQUIRE(snapshot.GetUses() == 1);
         REQUIRE(map.GetCount() == PairCount);
         REQUIRE(snapshot.GetCount() == HalfCount);

         Map_CheckIntegrity(map,      pairs, 0, PairCount, holdersOf);
         Map_CheckIntegrity(snapshot, pairs, 0, HalfCount, holdersOf);

         for (int i = HalfCount; i < PairCount; ++i)
            REQUIRE(snapshot.Find(**pairs.keys[i]).IsEmpty());
      }
   }

   REQUIRE(memoryState.Assert());
   REQUIRE_FALSE(Allocator::CollectGarbage());
}
