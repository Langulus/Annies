///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#include "TestMapCommon.hpp"
#include <algorithm>
#include <array>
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

   struct FooterTestGlobalFirst {
      using CTTI_Component = Yup;
      using HeapRequest = Com::PerElement<uint8_t, 2>;
      using Id = Values<0, 1>;
      static constexpr int ComponentPrecedence = 0;
   };

   struct FooterTestGlobalOtherProvider {
      using CTTI_Component = Yup;
      using HeapRequest = Com::PerElement<uint32_t>;
      using Id = Values<2>;
      static constexpr int ComponentPrecedence = 0;
   };

   struct FooterTestGlobalLast {
      using CTTI_Component = Yup;
      using HeapRequest = Com::PerElement<uint8_t>;
      using Id = Values<1>;
      static constexpr int ComponentPrecedence = 0;
   };

   struct FooterTestGlobalGroup {
      using CTTI_Component = Yup;
      using Subcomponents = Types<FooterTestGlobalFirst, FooterTestGlobalOtherProvider, FooterTestGlobalLast>;
   };

   using FooterProbeContainer = Com::Container<
      FooterTestProvider, FooterTestGroup, FooterTestGlobalGroup, FooterTestLast>;
   using FooterProbeHeap = Com::HeapMovable<8, 2, HeapEntry<0, uint8_t*>, HeapEntry<1, uint8_t*>>;

   struct FooterResizeProbe : FooterProbeContainer, FooterProbeHeap {
      using CTTI_Container = Yup;
      using ComponentList = FooterProbeContainer::ComponentList;
      using FooterProbeContainer::CountHeapFooterRequests;
      using FooterProbeContainer::CountHeapRequests;
      using FooterProbeHeap::RemapLocalHeapRequests;
      using FooterProbeHeap::TransferLocalHeapRequests;
      using FooterProbeHeap::RemapGlobalHeapRequests;
      using FooterProbeHeap::TransferGlobalHeapRequests;

      ::std::array<uint8_t, 256> bytes;

      template<Cid>
      size_t GetIndirections() const { return 2; }

      template<Cid>
      auto* GetLocalHeap(size_t reserved) {
         return bytes.data() + (reserved == 8 ? 0 : 20);
      }

      template<Cid>
      auto const* GetLocalHeap(size_t reserved) const {
         return bytes.data() + (reserved == 8 ? 0 : 20);
      }

      auto* GetGlobalHeap(size_t reserved) {
         return bytes.data() + (reserved == 8 ? 0 : 20);
      }

      auto const* GetGlobalHeap(size_t reserved) const {
         return bytes.data() + (reserved == 8 ? 0 : 20);
      }
   };

   using FooterSecondDimensionContainer = Com::Container<FooterTestProvider, FooterTestGlobalLast>;

   struct FooterSecondDimensionProbe : FooterSecondDimensionContainer, FooterProbeHeap {
      using CTTI_Container = Yup;
      using ComponentList = FooterSecondDimensionContainer::ComponentList;
      using FooterSecondDimensionContainer::CountHeapFooterRequests;
      using FooterSecondDimensionContainer::CountHeapRequests;
      using FooterProbeHeap::RemapAllHeapRequests;
      using FooterProbeHeap::TransferAllHeapRequests;

      ::std::array<uint8_t, 64> bytes;
      size_t reserved = 8;

      template<Cid>
      size_t GetIndirections() const { return 0; }

      template<Cid>
      auto* GetLocalHeap(size_t) { return bytes.data(); }

      template<Cid>
      auto const* GetLocalHeap(size_t) const { return bytes.data(); }

      template<Cid>
      auto* GetLocalData(size_t) { return bytes.data() + 32; }

      template<Cid>
      size_t GetStride() const { return 1; }

      auto* GetGlobalHeap(size_t) { return bytes.data(); }
      auto const* GetGlobalHeap(size_t) const { return bytes.data(); }
      auto const* GetHeapInner() const { return bytes.data(); }
      size_t GetReserved() const { return reserved; }
      void SetReservedInner(size_t value) { reserved = value; }
   };

   void CheckFooterBytes(uint8_t const* bytes, size_t count, uint8_t expected) {
      for (size_t i = 0; i < count; ++i)
         CHECK(bytes[i] == expected);
   }
}

TEST_CASE("Abandoning an empty reserved map preserves its usable capacity") {
   Allocation const* allocation = nullptr;
   size_t capacity = 0;
   {
      auto map = [&] {
         TMap<int, int> source;
         source.Reserve(16);
         allocation = source.GetAllocation();
         capacity = source.GetReserved();
         REQUIRE(allocation);
         return TMap<int, int> {Abandon(source)};
      }();
      REQUIRE(map.IsEmpty());
      REQUIRE(map.GetReserved() == capacity);
      REQUIRE(map.GetAllocation() == allocation);
      map.Merge(1, 2);
      REQUIRE(map.Find(1).GetVal() == 2);
      REQUIRE(map.GetAllocation() == allocation);
   }

   REQUIRE_FALSE(Allocator::CollectGarbage());
}

TEST_CASE("Local footer offsets traverse nested components") {
   constexpr auto first = FooterTestContainer::GetHeapFooterOffset<FooterTestFirst, 0>(8, 3);
   constexpr auto second = FooterTestContainer::GetHeapFooterOffset<FooterTestSecond, 0>(8, 3);
   constexpr auto last = FooterTestContainer::GetHeapFooterOffset<FooterTestLast, 0>(8, 3);

   CHECK(first == 0);
   CHECK(second == 8 * 3 * sizeof(uint8_t));
   CHECK(last == second + 4 * sizeof(uint16_t));
}

TEST_CASE("Nested local footers survive resizing") {
   FooterResizeProbe source;
   FooterResizeProbe target;
   source.bytes.fill(0xA5);
   target.bytes.fill(0xA5);

   SUBCASE("Growing") {
      auto* old = source.GetLocalHeap<0>(8);
      ::std::fill_n(old, 16, 0x11);
      ::std::fill_n(old + 16, 8, 0x22);
      ::std::fill_n(old + 24, 8, 0x33);

      uint8_t const* resized = nullptr;
      SUBCASE("In place") {
         source.RemapLocalHeapRequests<0, false>(8, 16);
         resized = source.GetLocalHeap<0>(16);
      }
      SUBCASE("Moved") {
         target.TransferLocalHeapRequests<0, false>(source, 8, 16);
         resized = target.GetLocalHeap<0>(16);
      }

      CheckFooterBytes(resized, 16, 0x11);
      CheckFooterBytes(resized + 16, 16, 0);
      CheckFooterBytes(resized + 32, 8, 0x22);
      CheckFooterBytes(resized + 40, 8, 0);
      CheckFooterBytes(resized + 48, 8, 0x33);
      CheckFooterBytes(resized + 56, 8, 0);
   }

   SUBCASE("Shrinking") {
      auto* old = source.GetLocalHeap<0>(16);
      ::std::fill_n(old, 32, 0x11);
      ::std::fill_n(old + 32, 16, 0x22);
      ::std::fill_n(old + 48, 16, 0x33);

      uint8_t const* resized = nullptr;
      SUBCASE("In place") {
         source.RemapLocalHeapRequests<0, true>(16, 8);
         resized = source.GetLocalHeap<0>(8);
      }
      SUBCASE("Moved") {
         target.TransferLocalHeapRequests<0, true>(source, 16, 8);
         resized = target.GetLocalHeap<0>(8);
         CHECK(resized[32] == 0xA5);
      }

      CheckFooterBytes(resized, 16, 0x11);
      CheckFooterBytes(resized + 16, 8, 0x22);
      CheckFooterBytes(resized + 24, 8, 0x33);
   }

   SUBCASE("Growing from a zero-sized divided request") {
      auto* old = source.GetLocalHeap<0>(1);
      ::std::fill_n(old, 2, 0x11);
      old[2] = 0x33;

      uint8_t const* resized = nullptr;
      SUBCASE("In place") {
         source.RemapLocalHeapRequests<0, false>(1, 2);
         resized = source.GetLocalHeap<0>(2);
      }
      SUBCASE("Moved") {
         target.TransferLocalHeapRequests<0, false>(source, 1, 2);
         resized = target.GetLocalHeap<0>(2);
      }

      CheckFooterBytes(resized, 2, 0x11);
      CheckFooterBytes(resized + 2, 4, 0);
      CHECK(resized[6] == 0x33);
      CHECK(resized[7] == 0);
   }
}

TEST_CASE("Nested global footers survive resizing") {
   FooterResizeProbe source;
   FooterResizeProbe target;
   source.bytes.fill(0xA5);
   target.bytes.fill(0xA5);

   SUBCASE("Growing") {
      auto* old = source.GetGlobalHeap(8);
      ::std::fill_n(old, 4, 0x44);
      ::std::fill_n(old + 4, 8, 0x55);

      uint8_t const* resized = nullptr;
      SUBCASE("In place") {
         source.RemapGlobalHeapRequests<false>(8, 16);
         resized = source.GetGlobalHeap(16);
      }
      SUBCASE("Moved") {
         target.TransferGlobalHeapRequests<false>(source, 8, 16);
         resized = target.GetGlobalHeap(16);
      }

      CheckFooterBytes(resized, 4, 0x44);
      CheckFooterBytes(resized + 4, 4, 0);
      CheckFooterBytes(resized + 8, 8, 0x55);
      CheckFooterBytes(resized + 16, 8, 0);
   }

   SUBCASE("Shrinking") {
      auto* old = source.GetGlobalHeap(16);
      ::std::fill_n(old, 8, 0x44);
      ::std::fill_n(old + 8, 16, 0x55);

      uint8_t const* resized = nullptr;
      SUBCASE("In place") {
         source.RemapGlobalHeapRequests<true>(16, 8);
         resized = source.GetGlobalHeap(8);
      }
      SUBCASE("Moved") {
         target.TransferGlobalHeapRequests<true>(source, 16, 8);
         resized = target.GetGlobalHeap(8);
         CHECK(resized[12] == 0xA5);
      }

      CheckFooterBytes(resized, 4, 0x44);
      CheckFooterBytes(resized + 4, 8, 0x55);
   }

   SUBCASE("Growing from a zero-sized divided request") {
      source.GetGlobalHeap(1)[0] = 0x55;

      uint8_t const* resized = nullptr;
      SUBCASE("In place") {
         source.RemapGlobalHeapRequests<false>(1, 2);
         resized = source.GetGlobalHeap(2);
      }
      SUBCASE("Moved") {
         target.TransferGlobalHeapRequests<false>(source, 1, 2);
         resized = target.GetGlobalHeap(2);
      }

      CHECK(resized[0] == 0);
      CHECK(resized[1] == 0x55);
      CHECK(resized[2] == 0);
   }
}

TEST_CASE("Resize footers belonging only to a later dimension") {
   FooterSecondDimensionProbe source;
   FooterSecondDimensionProbe target;
   source.bytes.fill(0x55);
   target.bytes.fill(0xA5);

   SUBCASE("In place") {
      source.RemapAllHeapRequests(16);
      CheckFooterBytes(source.bytes.data(), 8, 0x55);
      CheckFooterBytes(source.bytes.data() + 8, 8, 0);
      CHECK(source.GetReserved() == 16);
   }
   SUBCASE("Moved") {
      target.TransferAllHeapRequests(source, 16);
      CheckFooterBytes(target.bytes.data(), 8, 0x55);
      CheckFooterBytes(target.bytes.data() + 8, 8, 0);
      CHECK(target.GetReserved() == 16);
   }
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
