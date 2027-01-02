///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#include "TestManyCommon.hpp"
#include <Langulus/CAPI/RTTI.h>
#include <Langulus/Neat.hpp>
#include <Langulus/TSet.hpp>
#include <array>

TEST_CASE("Replacing typed sequences preserves the source") {
   const TMany<int> values {1, 2, 1, 2, 3};
   const TMany<int> pattern {1, 2};
   const TMany<int> replacement {4, 5, 6};
   const TMany<int> expected {4, 5, 6, 4, 5, 6, 3};
   const TMany<int> original {1, 2, 1, 2, 3};
   REQUIRE(values.Replace(pattern, replacement) == expected);
   REQUIRE(values == original);
   const TMany<int> empty;
   const TMany<int> remainder {3};
   REQUIRE(values.Replace(pattern, empty) == remainder);
   REQUIRE(values.Replace(empty, replacement) == original);
   REQUIRE(values.Replace(values, values) == original);

   const TMany<Text> words {Text {"one"}, Text {"two"}, Text {"three"}};
   const TMany<Text> one {Text {"one"}};
   const TMany<Text> other {Text {"other"}};
   const auto changed = words.Replace(one, other);
   REQUIRE(changed.GetCount() == 3);
   REQUIRE(changed[0] == "other");
   REQUIRE(changed[1] == "two");
   REQUIRE(words[0] == "one");
   REQUIRE(words[1] == "two");
}

#if LANGULUS_FEATURE(MANAGED_REFLECTION)
TEST_CASE("Searching an erased range honors reflected POD equality") {
   struct Value { int key; int ignored; };
   LangulusRTTITypeDescriptor descriptor {};
   descriptor.name = "ManyRangeKey";
   descriptor.size = sizeof(Value);
   descriptor.alignment = alignof(Value);
   descriptor.equal = [](const void* lhs, const void* rhs) {
      return static_cast<Value const*>(lhs)->key == static_cast<Value const*>(rhs)->key;
   };
   descriptor.hash = [](void* value) -> LangulusHash {
      return static_cast<Value const*>(value)->key;
   };
   const auto* type = LangulusTypeRegisterDescriptor(&descriptor);
   REQUIRE(type);
   const DMeta meta {reinterpret_cast<RTTI::DefinitionData const*>(type)};
   Value values[] {{1, 1}, {9, 2}, {1, 3}, {2, 4}, {1, 5}};
   Value pattern[] {{1, 6}, {2, 7}};
   const Many source {Absorb, RTTI::Block {values, meta, 5}};
   const Many match {Absorb, RTTI::Block {pattern, meta, 2}};

   const auto forward = source.FindRange(match);
   const auto backward = source.FindRange<true>(match);
   REQUIRE(forward);
   REQUIRE(backward);
   CHECK(forward.GetRaw() == &values[2]);
   CHECK(backward.GetRaw() == &values[2]);
   CHECK_FALSE(source.FindRange(match, 3));
}
#endif


TEST_CASE("Deepening heterogeneous insertions preserves only meaningful existing content") {
   const auto checkValues = [](Many const& values, size_t offset) {
      REQUIRE(values.IsDeep());
      REQUIRE(values.GetCount() == offset + 3);
      REQUIRE(values.AsAt<Many>(offset).As<int>() == 42);
      REQUIRE(values.AsAt<Many>(offset + 1).As<char>() == 'x');
      REQUIRE(values.AsAt<Many>(offset + 2).As<Text>() == "text");
   };

   SUBCASE("Constructing a heterogeneous container") {
      Many values {42, 'x', Text {"text"}};
      checkValues(values, 0);
   }

   SUBCASE("Inserting into an empty reserved container") {
      Many values = Many::Typed(MetaOf<int>());
      values.Reserve(4);
      REQUIRE(values.Insert(42, 'x', Text {"text"}) == 3);
      checkValues(values, 0);
   }

   SUBCASE("Inserting at a position in an empty container") {
      Many values;
      REQUIRE(values.InsertAt(Index::Front, 42, 'x', Text {"text"}) == 3);
      checkValues(values, 0);
   }

   SUBCASE("Inserting into a populated container") {
      Many values {7};
      REQUIRE(values.Insert(42, 'x', Text {"text"}) == 3);
      REQUIRE(values.AsAt<Many>(0).As<int>() == 7);
      checkValues(values, 1);
   }

   SUBCASE("Inserting one incompatible value into a populated container") {
      Many values {7};
      REQUIRE(values.Insert('x') == 1);
      REQUIRE(values.GetCount() == 2);
      REQUIRE(values.AsAt<Many>(0).As<int>() == 7);
      REQUIRE(values.AsAt<Many>(1).As<char>() == 'x');
   }

   SUBCASE("Inserting into an empty missing container") {
      Many values = Many::Past();
      values.SetType<int>();
      values.Reserve(4);
      REQUIRE(values.Insert(42, 'x', Text {"text"}) == 3);
      REQUIRE(values.AsAt<Many>(0).IsPast());
      REQUIRE(values.AsAt<Many>(0).IsEmpty());
      REQUIRE(values.AsAt<Many>(0).IsExact<int>());
      checkValues(values, 1);
   }

   SUBCASE("Inserting an explicit empty element") {
      Many values {Piecewise, Many {}, 42, 'x', Text {"text"}};
      REQUIRE(values.AsAt<Many>(0).IsDeep());
      REQUIRE(values.AsAt<Many>(0).AsAt<Many>(0).IsEmpty());
      checkValues(values, 1);
   }

   REQUIRE_FALSE(Allocator::CollectGarbage());
}

SCENARIO("Inserting reflected arrays as values") {
   using Vector = std::array<int, 3>;
   static_assert(CT::Array<Vector> and not CT::BoundedArray<Vector>);
   const Vector first {1, 2, 3};
   const Vector second {4, 5, 6};

   WHEN("Inserting into typed and type-erased sequences") {
      TMany<Vector> typed;
      REQUIRE(typed.Insert(first) == 1);
      REQUIRE(typed.InsertAt(Index::Front, Refer(second)) == 1);
      REQUIRE(typed.GetCount() == 2);
      REQUIRE(typed[0] == second);
      REQUIRE(typed[1] == first);

      Many erased;
      REQUIRE(erased.Insert(first) == 1);
      REQUIRE(erased.GetCount() == 1);
      REQUIRE(erased.IsExact<Vector>());
      REQUIRE(erased.AsAt<Vector>(0) == first);
   }

   WHEN("Inserting a native array of reflected arrays") {
      const Vector values[] {first, second};
      TMany<Vector> typed;
      REQUIRE(typed.Insert(values) == 2);
      REQUIRE(typed.GetCount() == 2);
      REQUIRE(typed[0] == first);
      REQUIRE(typed[1] == second);

      TMany<Vector> mixed;
      REQUIRE(mixed.Insert(values, first) == 3);
      REQUIRE(mixed.GetCount() == 3);
      REQUIRE(mixed[0] == first);
      REQUIRE(mixed[1] == second);
      REQUIRE(mixed[2] == first);

      Many erased;
      REQUIRE(erased.InsertAt(Index::Front, values, first) == 3);
      REQUIRE(erased.IsExact<Vector>());
      REQUIRE(erased.GetCount() == 3);
      REQUIRE(erased.AsAt<Vector>(2) == first);
   }

   WHEN("Inserting and merging nested native arrays of reflected arrays") {
      const Vector values[2][2] {{first, second}, {first, second}};
      TMany<Vector> inserted;
      REQUIRE(inserted.Insert(Refer(values)) == 4);
      REQUIRE(inserted.GetCount() == 4);
      REQUIRE(inserted[0] == first);
      REQUIRE(inserted[1] == second);
      REQUIRE(inserted[2] == first);
      REQUIRE(inserted[3] == second);

      TMany<Vector> concatenated;
      concatenated += values;
      auto appended = TMany<Vector> {} + values;
      auto prepended = values + TMany<Vector> {};
      REQUIRE(concatenated.GetCount() == 4);
      REQUIRE(appended.GetCount() == 4);
      REQUIRE(prepended.GetCount() == 4);
      for (size_t i = 0; i < 4; ++i) {
         REQUIRE(concatenated[i] == inserted[i]);
         REQUIRE(appended[i] == inserted[i]);
         REQUIRE(prepended[i] == inserted[i]);
      }

      TMany<Vector> merged;
      REQUIRE(merged.Merge(Refer(values)) == 2);
      REQUIRE(merged.GetCount() == 2);
      REQUIRE(merged[0] == first);
      REQUIRE(merged[1] == second);

      TSet<Vector> set;
      REQUIRE(set.Merge(Refer(values)) == 2);
      REQUIRE(set.GetCount() == 2);
      REQUIRE(set.Contains(first));
      REQUIRE(set.Contains(second));
   }

   WHEN("Using insertion and concatenation operators") {
      TMany<Vector> typed;
      typed << first;
      typed += second;
      REQUIRE(typed.GetCount() == 2);
      REQUIRE(typed[0] == first);
      REQUIRE(typed[1] == second);
      auto appended = typed + first;
      auto prepended = second + typed;
      REQUIRE(appended.GetCount() == 3);
      REQUIRE(appended[2] == first);
      REQUIRE(prepended.GetCount() == 3);
      REQUIRE(prepended[0] == second);
   }

   WHEN("Merging into sequences and sets") {
      TMany<Vector> typed;
      REQUIRE(typed.Merge(first) == 1);
      REQUIRE(typed.Merge(first) == 0);
      REQUIRE(typed.Merge(second) == 1);
      REQUIRE(typed.GetCount() == 2);
      REQUIRE(typed[0] == first);
      REQUIRE(typed[1] == second);

      TSet<Vector> set;
      REQUIRE(set.Merge(first) == 1);
      REQUIRE(set.Merge(first) == 0);
      REQUIRE(set.Merge(second) == 1);
      REQUIRE(set.GetCount() == 2);
      REQUIRE(set.Contains(first));
      REQUIRE(set.Contains(second));
   }

   WHEN("Inserting into a descriptor") {
      Neat descriptor {first};
      REQUIRE(descriptor.GetCount() == 1);
      REQUIRE(descriptor.IsExact<Vector>());

      const Vector values[] {first, second};
      Neat arrayDescriptor;
      REQUIRE(arrayDescriptor.Insert(Refer(values)) == 2);
      REQUIRE(arrayDescriptor.GetCount() == 2);
      REQUIRE(arrayDescriptor.IsExact<Vector>());
   }
}

SCENARIO("Converting nested native arrays on insertion") {
   const int values[2][2] {{1, 2}, {3, 4}};
   Text expected;
   expected.Insert(1);
   expected.Insert(2);
   expected.Insert(3);
   expected.Insert(4);

   Text inserted;
   inserted.Insert(values);
   REQUIRE(inserted == expected);

   Text concatenated;
   concatenated += values;
   REQUIRE(concatenated == expected);

   const char characters[] {'a', 'b'};
   Text text;
   REQUIRE(text.Insert(characters) == 2);
   REQUIRE(text == "ab");
   Text merged;
   REQUIRE(merged.Merge(characters) == 2);
   REQUIRE(merged == "ab");
}

SCENARIO("Merging at a position") {
   WHEN("Merging into an empty preallocated sequence") {
      TMany<int> values;
      values.Reserve(8);
      REQUIRE(values.MergeAt(Index::Front, 2) == 1);
      REQUIRE(values.GetCount() == 1);
      REQUIRE(values[0] == 2);
      REQUIRE(values.MergeAt(Index::Front, 2) == 0);
   }

   WHEN("Merging arrays and multiple arguments into a shared sequence") {
      TMany<int> values {1, 4};
      TMany<int> original {values};
      const int additions[2][2] {{2, 3}, {2, 1}};
      REQUIRE(values.MergeAt(1, Refer(additions), 3, 5) == 3);
      REQUIRE(values.GetCount() == 5);
      REQUIRE(values[0] == 1);
      REQUIRE(values[1] == 2);
      REQUIRE(values[2] == 3);
      REQUIRE(values[3] == 5);
      REQUIRE(values[4] == 4);
      REQUIRE(original.GetCount() == 2);
      REQUIRE(original[0] == 1);
      REQUIRE(original[1] == 4);

      TMany<int> inserted {original};
      REQUIRE(inserted.InsertAt(1, 7) == 1);
      REQUIRE(inserted.GetCount() == 3);
      REQUIRE(inserted[0] == 1);
      REQUIRE(inserted[1] == 7);
      REQUIRE(inserted[2] == 4);
      REQUIRE(original.GetCount() == 2);

      values >>= 0;
      REQUIRE(values[0] == 0);
      REQUIRE(values.MergeAt(Index::Back, 6) == 1);
      REQUIRE(values[values.GetCount() - 1] == 6);
   }

   WHEN("Merging reflected values and a range") {
      using Vector = std::array<int, 3>;
      const Vector first {1, 2, 3};
      const Vector second {4, 5, 6};
      Many erased;
      REQUIRE(erased.MergeAt(Index::Front, first) == 1);
      REQUIRE(erased.MergeAt(Index::Front, first) == 0);
      REQUIRE(erased.MergeAt(Index::Front, second) == 1);
      REQUIRE(erased.GetCount() == 2);
      REQUIRE(erased.AsAt<Vector>(0) == second);
      REQUIRE(erased.AsAt<Vector>(1) == first);

      const Vector vectors[] {second, first, second};
      TMany<Vector> typed;
      REQUIRE(typed.MergeAt(Index::Front, vectors) == 2);
      REQUIRE(typed.GetCount() == 2);
      REQUIRE(typed[0] == second);
      REQUIRE(typed[1] == first);

      TMany<int> target {1, 4};
      TMany<int> source {2, 3, 2, 4};
      REQUIRE(target.MergeRangeAt(1, source) == 2);
      REQUIRE(target.GetCount() == 4);
      REQUIRE(target[0] == 1);
      REQUIRE(target[1] == 2);
      REQUIRE(target[2] == 3);
      REQUIRE(target[3] == 4);

      Many erasedSource {5, 6, 5};
      REQUIRE(target.MergeRangeAt(Index::Back, erasedSource) == 2);
      REQUIRE(target[4] == 5);
      REQUIRE(target[5] == 6);
      REQUIRE(target.MergeRangeAt(Index::Front, target) == 0);
      REQUIRE(target.GetCount() == 6);
   }

   WHEN("Merging serialized values at a position") {
      Text text {"24"};
      REQUIRE(text.MergeAt(Index::Front, 123) == 2);
      REQUIRE(text == "1324");
      REQUIRE(text.MergeAt(Index::Back, 13) == 0);

      Text mixed {"B"};
      REQUIRE(mixed.MergeAt(Index::Front, 'a', 112, 'z') == 4);
      REQUIRE(mixed == "a12zB");

      Text appended {"13"};
      REQUIRE(appended.Merge(123) == 1);
      REQUIRE(appended == "132");

      Many characters {'a', 'b', 'a'};
      Text fromErased {"b"};
      REQUIRE(fromErased.MergeRangeAt(Index::Front, characters) == 1);
      REQUIRE(fromErased == "ab");

      Text source {"xy"};
      auto handle = source.GetHandle();
      Text fromHandle {"z"};
      REQUIRE(fromHandle.MergeAt(Index::Front, handle) == 1);
      REQUIRE(fromHandle == "xz");
   }

   WHEN("Cloning a range into itself") {
      ScopedElement<int*, true> item {42};
      TMany<int*> values;
      values.Insert(*item);
      REQUIRE(values.MergeRangeAt(Index::Front, Clone(values)) == 1);
      REQUIRE(values.GetCount() == 2);
      REQUIRE(values[0] != values[1]);
      REQUIRE(*values[0] == 42);
      REQUIRE(*values[1] == 42);
   }

   REQUIRE_FALSE(Allocator::CollectGarbage());
}


SCENARIO("Pushing one sparse container, and then two more, one being the first") {
   static MemoryState memoryState;

   GIVEN("An empty container") {
      ScopedElement<Many*, true> p1 {1};
      ScopedElement<Many*, true> p2 {1};
   
      auto entry1 = p1.entries[1];
      auto entry2 = p2.entries[1];
      REQUIRE(entry1->GetUses() == 1);
      REQUIRE(entry2->GetUses() == 1);
   
      Many pack;

      WHEN("Pushed the first pointer") {
         REQUIRE_NOTHROW(pack << *p1);

         REQUIRE(pack == *p1);
         REQUIRE(pack.GetCount() == 1);
         REQUIRE(pack.IsExact<Many*>());
         REQUIRE(DenseCast(*p1).GetUses() == 1);
         REQUIRE(DenseCast(*p2).GetUses() == 1);

         #if LANGULUS_FEATURE(MANAGED_MEMORY)
            REQUIRE(entry1->GetUses() == 2);
            REQUIRE(entry2->GetUses() == 1);
         #else
            REQUIRE(entry1->GetUses() == 1);
            REQUIRE(entry2->GetUses() == 1);
         #endif

         THEN("Push-back the first again and then the second") {
            REQUIRE_NOTHROW(pack << *p1);

            #if LANGULUS_FEATURE(MANAGED_MEMORY)
               REQUIRE(pack.GetEntries()[0] == entry1);
               REQUIRE(pack.GetEntries()[1] == entry1);
               REQUIRE(entry1->GetUses() == 3);
               REQUIRE(entry2->GetUses() == 1);
            #else
               REQUIRE(pack.GetEntries()[0] == nullptr);
               REQUIRE(pack.GetEntries()[1] == nullptr);
               REQUIRE(entry1->GetUses() == 1);
               REQUIRE(entry2->GetUses() == 1);
            #endif

            REQUIRE_NOTHROW(pack << *p2);

            #if LANGULUS_FEATURE(MANAGED_MEMORY)
               REQUIRE(pack.GetEntries()[0] == entry1);
               REQUIRE(pack.GetEntries()[1] == entry1);
               REQUIRE(pack.GetEntries()[2] == entry2);
               REQUIRE(entry1->GetUses() == 3);
               REQUIRE(entry2->GetUses() == 2);
            #else
               REQUIRE(pack.GetEntries()[0] == nullptr);
               REQUIRE(pack.GetEntries()[1] == nullptr);
               REQUIRE(pack.GetEntries()[2] == nullptr);
               REQUIRE(entry1->GetUses() == 1);
               REQUIRE(entry2->GetUses() == 1);
            #endif

            REQUIRE(pack.GetCount() == 3);
            REQUIRE(pack.IsExact<Many*>());
            REQUIRE(DenseCast(*p1).GetUses() == 1);
            REQUIRE(DenseCast(*p2).GetUses() == 1);
         }

         THEN("Push-front the first again and then the second") {
            REQUIRE_NOTHROW(pack >> *p1);

            #if LANGULUS_FEATURE(MANAGED_MEMORY)
               REQUIRE(pack.GetEntries()[0] == entry1);
               REQUIRE(pack.GetEntries()[1] == entry1);
               REQUIRE(entry1->GetUses() == 3);
               REQUIRE(entry2->GetUses() == 1);
            #else
               REQUIRE(pack.GetEntries()[0] == nullptr);
               REQUIRE(pack.GetEntries()[1] == nullptr);
               REQUIRE(entry1->GetUses() == 1);
               REQUIRE(entry2->GetUses() == 1);
            #endif

            REQUIRE_NOTHROW(pack >> *p2);

            #if LANGULUS_FEATURE(MANAGED_MEMORY)
               REQUIRE(pack.GetEntries()[0] == entry2);
               REQUIRE(pack.GetEntries()[1] == entry1);
               REQUIRE(pack.GetEntries()[2] == entry1);
               REQUIRE(entry1->GetUses() == 3);
               REQUIRE(entry2->GetUses() == 2);
            #else
               REQUIRE(pack.GetEntries()[0] == nullptr);
               REQUIRE(pack.GetEntries()[1] == nullptr);
               REQUIRE(pack.GetEntries()[2] == nullptr);
               REQUIRE(entry1->GetUses() == 1);
               REQUIRE(entry2->GetUses() == 1);
            #endif

            REQUIRE(pack.GetCount() == 3);
            REQUIRE(pack.IsExact<Many*>());
            REQUIRE(DenseCast(*p1).GetUses() == 1);
            REQUIRE(DenseCast(*p2).GetUses() == 1);
         }

         THEN("Compose-back the first again and then the second, but packed together") {
            REQUIRE_NOTHROW(pack.Compose(Many {*p1, *p2}));

            REQUIRE(pack.GetCount() == 3);
            REQUIRE(pack.IsExact<Many*>());
            REQUIRE(DenseCast(*p1).GetUses() == 1);
            REQUIRE(DenseCast(*p2).GetUses() == 1);

            #if LANGULUS_FEATURE(MANAGED_MEMORY)
               REQUIRE(entry1->GetUses() == 3);
               REQUIRE(entry2->GetUses() == 2);
            #else
               REQUIRE(entry1->GetUses() == 1);
               REQUIRE(entry2->GetUses() == 1);
            #endif
         }

         THEN("Compose-front the first again and then the second, but packed together") {
            REQUIRE_NOTHROW(pack.ComposeAt(Index::Front, Many {*p1, *p2}));

            REQUIRE(pack.GetCount() == 3);
            REQUIRE(pack.IsExact<Many*>());
            REQUIRE(DenseCast(*p1).GetUses() == 1);
            REQUIRE(DenseCast(*p2).GetUses() == 1);

            #if LANGULUS_FEATURE(MANAGED_MEMORY)
               REQUIRE(entry1->GetUses() == 3);
               REQUIRE(entry2->GetUses() == 2);
            #else
               REQUIRE(entry1->GetUses() == 1);
               REQUIRE(entry2->GetUses() == 1);
            #endif
         }
      }
   }

   REQUIRE(memoryState.Assert());
   REQUIRE_FALSE(Allocator::CollectGarbage());
}
