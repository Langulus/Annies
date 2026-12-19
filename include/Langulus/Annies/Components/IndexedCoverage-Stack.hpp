///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "Indexed-Common.hpp"


namespace Langulus::Annies::Component
{
   ///                                                                        
   /// Provides bidirectional element access by tracking bitwise coverage.    
   /// Keeps a local pointer to the coverage table for faster and more        
   /// cache-friendly access.                                                 
   ///   @tparam ID the provider we're indexing                               
   ///   @tparam SHARED providers that share the same indexing scheme         
   template<Cid ID, Cid...SHARED>
   struct IndexedCoverageStack : IndexedCommon<ID, SHARED...> {
      /// Refers back to this particular component instance through the       
      /// deduced 'this'. Just for convenience. It is #undef-ed at the end of 
      /// this file.                                                          
      #define ThisCom self.IndexedCoverageStack<ID, SHARED...>

      using Base             = IndexedCommon<ID, SHARED...>;
      using TableType        = uint32_t;
      static constexpr size_t BitsPerCell = sizeof(TableType)*8;
      using HeapRequest      = PerElement<TableType, BitsPerCell>;
      using StackRequest     = TableType*;
      using IteratorCategory = ::std::bidirectional_iterator_tag;
      using Id               = typename Base::Id;

      static constexpr IndexingStyle Indexed = IndexingStyle::IndexedCoverage;
      template<Cid SID>
      static constexpr bool Relevant = Id::template Contains<SID>;

      /// Check if coverage table slot is occupied                            
      template<Cid SID = ID> requires Relevant<SID>
      constexpr bool IsSlotOccupied(this auto const& self, size_t slot) noexcept {
         if (ThisCom::GetCoverageTableInner()) {
            size_t const idx = slot / BitsPerCell;
            size_t const bit = size_t {1} << (slot % BitsPerCell);
            return (ThisCom::GetCoverageTableInner()[idx] & bit) != 0;
         }
         return false;
      }

      /// Get the start of the coverage table                                 
      template<Cid SID = ID> requires Relevant<SID>
      constexpr auto GetCoverageTable(this auto const& self) noexcept -> TableType const* {
         return ThisCom::GetCoverageTableInner();
      }

      /// Get the end of the coverage table                                   
      /*template<Cid SID = ID> requires Relevant<SID>
      constexpr auto GetCoverageTableEnd(this auto const& self) noexcept -> TableType const* {
         return ThisCom::GetCoverageTableInner() + self.template GetReserved<SID>();
      }*/

   protected:
      LglsComHeapMovable(friend);
      LglsComIndexedCommon(friend);
      LglsComIndexedCommonHashed(friend);
      LglsComMerging(friend);
      LglsComRemoval(friend);

      template<CT::NotVoid T> friend struct THive;

      /// Get coverage table (inner)                                          
      template<Cid SID = ID> requires Relevant<SID>
      constexpr auto& GetCoverageTableInner(this auto&& self) noexcept {
         return self.template AccessStack<IndexedCoverageStack>();
      }
      
      /// Set the number of initialized elements                              
      template<Cid SID = ID> requires Relevant<SID>
      constexpr void SetCoverageTableInner(this auto& self, TableType const* c) noexcept {
         ThisCom::GetCoverageTableInner() = const_cast<TableType*>(c);
      }

      /// This method is called to erase the coverage table                   
      template<Cid SID = ID, class C> requires Relevant<SID>
      constexpr void ResetTable(this C& self) noexcept {
         const auto tableSize = (self.GetReservedInner() + BitsPerCell - 1) / BitsPerCell;
         memset(
            ThisCom::GetCoverageTableInner(), 0,
            tableSize * sizeof(TableType)
         );

         if constexpr (CT::HasImmovableHeap<C>) {
            // We have to reset the coverage table for all pages of an  
            // immovable heap.                                          
            auto* pages = self.GetPages();
            while (pages->next) {
               auto typed_next = static_cast<C*>(pages->next);
               typed_next->ResetTable();
               pages = typed_next->GetPages();
            }
         }
      }

      /// Occupy a coverage table slot                                        
      template<Cid SID = ID> requires Relevant<SID>
      constexpr void EnableSlot(this auto& self, size_t slot) assumptious {
         LglsAssumeDev(ThisCom::GetCoverageTableInner());
         size_t const idx = slot / BitsPerCell;
         size_t const bit = size_t {1} << (slot % BitsPerCell);
         ThisCom::GetCoverageTableInner()[idx] |= bit;
      }

      /// Free a coverage table slot                                          
      template<Cid SID = ID> requires Relevant<SID>
      constexpr void DisableSlot(this auto& self, size_t slot) assumptious {
         LglsAssumeDev(ThisCom::GetCoverageTableInner());
         size_t const idx = slot / BitsPerCell;
         size_t const bit = size_t {1} << (slot % BitsPerCell);
         ThisCom::GetCoverageTableInner()[idx] &= ~bit;
      }

      /// Default-initialize hash table to zero                               
      constexpr void ConstructDefault(this auto& self) noexcept {
         ThisCom::SetCoverageTableInner(nullptr);
      }

      /// MARK: SliceFrom                                                     
      /// Transfer from any kind of container, respecting intents.            
      /// Do it for a particular dimension.                                   
      ///   @param intent The intent and container to transfer from.          
      template<Cid D, class C, CT::Intent I> requires CT::Container<I>
      void SliceFrom(this C& self, I&& intent) {
         static_assert(CT::Disowned<I>);
         ThisCom::SetCoverageTableInner(intent->GetCoverageTable());
      }

      /// This method is called upon allocation to nullify table              
      constexpr void ConstructHeapRequestGlobal(this auto& self) noexcept {
         ThisCom::SetCoverageTableInner(self.template AccessHeap<IndexedCoverageStack, ID>());
         ThisCom::ResetTable();
      }

      /// Transfer from any kind of container, respecting intents             
      ///   @attention this is noop when constructing from deep intents,      
      ///      since element constructors might throw and stuff be partially  
      ///      inserted. In those cases, table is set by the heap components. 
      ///   @param intent the intent and container to transfer from           
      template<class SELF, CT::Intent I> requires CT::Container<I>
      void ConstructFrom(this SELF& self, I&& intent) {
         if constexpr (not CT::Copied<I> and not CT::Cloned<I> and CT::HeapAllocated<I>) {
            decltype(auto) from = LglsFwd(intent.what);
         
            ThisCom::SetCoverageTableInner(from.template GetCoverageTable<ID>());
         }
      }
      
      /// MARK: BrowseTable                                                   
      /// Browse table, converting contiguous index into table index and mask.
      ///                                                                     
      /// Table is indexed the following way. The 5 filled elements:          
      /// 0-16:  [X][ ][X][X][ ][ ][ ][ ]       [ ][ ][ ][X][X][ ][ ][ ]      
      /// Correspond to coverage bitmask:                                     
      ///    [0]: 1  0  1  1  0  0  0  0    [1]: 0  0  0  1  1  0  0  0       
      /// So indices are:                                                     
      ///         0     1  2                              3  4                
      ///   @param index the index to access with                             
      ///   @return absolute offset into the table                            
      template<CT::Container C>
      constexpr size_t BrowseTable(this C const& self, size_t index) assumptious {//TODO optimize with cookie
         LglsAssumeDev(self.GetReservedInner(), "Invalid reserve");
         LglsAssumeDev(self.GetCoverageTableInner(), "Invalid coverage table");

         const auto reserved = (self.GetReservedInner() + BitsPerCell - 1) / BitsPerCell;
         auto const tableBeg = self.GetCoverageTableInner();
         auto const tableEnd = tableBeg + reserved;
         auto table = tableBeg;
         while (table < tableEnd) {
            size_t const enabled_bits = ::std::popcount(*table);
            if (enabled_bits) {
               if (index < enabled_bits) {
                  TableType temp = *table;
                  size_t offset = ::std::countr_zero(temp);
                  while (index > 0) {
                     temp   = temp & (temp - 1); //~::std::bit_floor(temp);
                     offset = ::std::countr_zero(temp);
                     --index;
                  }
                  return (table - tableBeg) * BitsPerCell + offset;
               }

               index -= enabled_bits;
            }

            ++table;
         }

         LglsError("Should not be reached");
         return 0;
      }

      /// MARK: SimplifyIndex                                                 
      /// Convert an index to an offset.                                      
      /// Special indices will be contextualized.                             
      ///   @param index the index to simplify                                
      ///   @return a simple element offset into contiguous memory            
      template<CT::Container C, CT::Index INDEX>
      constexpr size_t SimplifyIndex(this C const& self, INDEX index) {
         LglsAssumeDev(not self.IsEmpty(), "Container can't be empty");

         if constexpr      (::std::same_as<INDEX, Index::Inner::All>)
            static_assert(false, "Index::All can't be used here");
         else if constexpr (::std::same_as<INDEX, Index::Inner::Many>)
            static_assert(false, "Index::Many can't be used here");
         else if constexpr (::std::same_as<INDEX, Index::Inner::Single>)
            static_assert(false, "Index::Single can't be used here");
         else if constexpr (::std::same_as<INDEX, Index::Inner::None>)
            static_assert(false, "Index::None can't be used here");
         else if constexpr (::std::same_as<INDEX, Index::Inner::Modal>)
            static_assert(false, "Index::Mode can't be used here");
         else if constexpr (::std::same_as<INDEX, Index::Inner::Front>)
            return ThisCom::BrowseTable(0);
         else if constexpr (::std::same_as<INDEX, Index::Inner::Middle>)
            return ThisCom::BrowseTable(self.GetCount() / 2);
         else if constexpr (::std::same_as<INDEX, Index::Inner::Back>)
            return ThisCom::BrowseTable(self.GetCount());
         else if constexpr (::std::same_as<INDEX, Index::Inner::Biggest>)
            return self.GetIndexLargest();
         else if constexpr (::std::same_as<INDEX, Index::Inner::Smallest>)
            return self.GetIndexSmallest();
         else if constexpr (::std::same_as<INDEX, Index::Inner::Random>)
            return self.GetIndexRandom();
         else if constexpr (::std::same_as<INDEX, Index::Inner::First>)
            return ThisCom::BrowseTable(0);
         else if constexpr (::std::same_as<INDEX, Index::Inner::Last>) {
            const auto c = self.GetCount();
            LglsAssert(c > 0, "Can't get last index");
            return ThisCom::BrowseTable(c - 1);
         }
         else if constexpr (requires { index.index; }) {
            // If index is negative, wrap it around (if in range)       
            const auto c = self.GetCount();
            if (index.index < 0) {
               LglsAssert(c + index.index < c and c + index.index >= 0,
                  "Integer index out of range");
               return ThisCom::BrowseTable(c + index.index);
            }

            LglsAssert(index.index < c,
               "Integer index out of range");
            return ThisCom::BrowseTable(index.index);
         }
         else {
            static_assert(CT::Integer<INDEX>, "Unsupported index type");

            // Unsafe, works only on assumptions.                       
            // Using an integer index explicitly makes a statement,     
            // that you know what you're doing.                         
            LglsAssert(static_cast<size_t>(index) <= self.GetCount(),
               "Integer index out of range");

            if constexpr (CT::Signed<INDEX>) {
               LglsAssumeUser(index >= 0,
                  "Integer index is below zero, "
                  "use Index::At for reverse indices instead"
               );
            }
            return ThisCom::BrowseTable(index);
         }
      }

      /// MARK: TableSearch                                                   
      /// Locate element handle inside the coverage pages                     
      ///   @attention assumes container is not empty                         
      ///   @attention assumes that container is of the same comparable type  
      ///   @attention operates only in the first dimension!                  
      ///   @param item the item to search for                                
      ///   @return handle of the found item                                  
      template<Cid SID = ID, class C, CT::NoIntent H> requires Relevant<SID>
      auto TableSearch(this C const& self, H const& item) assumptious -> DecideHandle<C> {
         static_assert(not CT::BoundedArray<H>);
         static_assert(CT::NotHandle<H> or not CT::Multidimensional<H>);

         // Decide the comparison function for type-erased tables       
         RTTI::DefinitionData::FCompareEqual comparer = nullptr;
         if constexpr (CT::Handle<H>) {
            if constexpr (CT::TypeErased<C> or CT::TypeErased<H>) {
               const auto type = self.template GetType<SID>();
               LglsAssumeDev(type.IsSame(item.template GetType<SID>()),
                  "Type mismatch");
               comparer = type.GetComparerEqual();
               LglsAssumeDev(comparer, "Type-erased data not comparable");
            }
            else {
               static_assert(CT::ComparableEqual<TypeOf<C, SID>, TypeOf<H, SID>>,
                  NameOf<TypeOf<C, SID>>() + " not comparable to " + NameOf<TypeOf<H, SID>>()
               );
            }
         }
         else {
            if constexpr (CT::TypeErased<C>) {
               const auto type = self.template GetType<SID>();
               LglsAssumeDev(type.IsSame(MetaDataOf<H>()),
                  "Type mismatch");
               comparer = type.GetComparerEqual();
               LglsAssumeDev(comparer, "Type-erased data not comparable");
            }
            else {
               static_assert(CT::ComparableEqual<TypeOf<C, SID>, H>,
                  NameOf<TypeOf<C, SID>>() + " not comparable to " + NameOf<H>()
               );
            }
         }

         // First attempt                                               
         auto found = ThisCom::TableSearchInner(item, comparer);
         if (found)
            return found;
      
         // First attempt failed, try other tables                      
         auto* pages = self.GetPages();
         while (pages->next) {
            auto typed_next = static_cast<C const*>(pages->next);
            found = typed_next->TableSearchInner(item, comparer);
            if (found)
               return found;
            pages = typed_next->GetPages();
         }

         // Nothing found if reached                                    
         return {};
      }
      
      /// MARK: TableSearchInner                                              
      /// Table search function for a specific page.                          
      ///   @attention works for single dimension SID                         
      ///   @return the handle at the match, empty handle if no match         
      template<Cid SID = ID, class C, CT::NoIntent H> requires Relevant<SID>
      auto TableSearchInner(
         this C const& self,
         H const& item,
         [[maybe_unused]] RTTI::DefinitionData::FCompareEqual comparer
      ) -> DecideHandle<C> {
         if (self.GetCountInner() == 0)
            return {};

         const size_t reserved = self.GetReservedInner();
         auto h = self.GetHandle();
         for (size_t slot = 0; slot < reserved; ++slot, ++h) {
            // Skip empty slots                                         
            if (not self.IsSlotOccupied(slot))
               continue;

            // Test value                                               
            if constexpr (CT::Handle<H>) {
               if constexpr (CT::TypeErased<C> or CT::TypeErased<H>) {
                  if (comparer(h.template GetRaw<SID>(), item.template GetRaw<SID>()))
                     return h;
               }
               else {
                  if (*h.template GetRaw<SID>() == *item.template GetRaw<SID>())
                     return h;
               }
            }
            else {
               if constexpr (CT::TypeErased<C>) {
                  if (comparer(h.template GetRaw<SID>(), &item))
                     return h;
               }
               else {
                  if (*h.template GetRaw<SID>() == item)
                     return h;
               }
            }
         }

         // If reached, then item wasn't found                          
         return {};
      }

      /// MARK: TableEmplace                                                  
      /// Table insertion function - picks a strategy of insertion and goes   
      /// through all cascading tables until a free spot is found.            
      ///   @param item item to insert                                        
      ///   @attention assumes there's at least one free spot, in any one of  
      ///      the cascades                                                   
      ///   @attention works in the dimension intersection between C's Id and 
      ///      H's Id. Data will be allocated for all relevant dimensions,    
      ///      but only the provided by H will be constructed!                
      ///   @attention assumes that reserved count is the same across all     
      ///      relevant dimensions                                            
      ///   @attention assumes that the same coverage table is used across all
      ///      relevant dimensions                                            
      ///   @return the absolute offset at which item was inserted            
      template<Cid SID = ID, class C> requires Relevant<SID>
      auto TableEmplace(this C& self, auto&&...arguments) -> DecideHandle<C> {
         // Try locally first                                           
         auto found = ThisCom::TableEmplaceInner(LglsFwd(arguments)...);
         if (found)
            return found;
      
         // First attempt failed, try other pages                       
         auto* pages = self.GetPages();
         while (pages->next) {
            auto typed_next = static_cast<C*>(pages->next);
            found = typed_next->TableEmplaceInner(LglsFwd(arguments)...);
            if (found)
               return found;
            pages = typed_next->GetPages();
         }

         return {};
      }

      template<Cid SID = ID, class C> requires Relevant<SID>
      auto TableEmplaceInner(this C& self, auto&&...arguments) -> DecideHandle<C> {
         const size_t reserved_local = self.GetReservedInner();
         if (self.GetCountInner() == reserved_local)
            return {};

         auto h = self.GetHandle();
         auto const beg = h;
         auto const end = h + reserved_local;
         
         while (h != end) {
            // Skip empty slots                                         
            const size_t slot = h - beg;
            if (self.IsSlotOccupied(slot)) {
               ++h;
               continue;
            }

            // Implant value                                            
            try {
               h.EmplaceConstruct(LglsFwd(arguments)...);
            }
            catch (...) {
               if (not self.GetCountInner()) {
                  if_available(h.ResetAllEntries());
                  const auto raw = h.template GetRaw<SID>();
                  const auto pageAllocation = self.template GetAllocation<SID>();

                  #if LANGULUS_FEATURE(MANAGED_MEMORY)
                     const auto elementAllocation = raw
                        ? Allocator::Find(raw)
                        : nullptr;
                     if (elementAllocation and elementAllocation != pageAllocation)
                        Allocator::Deallocate(DecvqAllCast(elementAllocation));
                  #endif

                  if (pageAllocation)
                     Allocator::Deallocate(DecvqAllCast(pageAllocation));
                  self.ResetAllAllocations();
               }
               throw;
            }

            self.GetCountInner() += 1;
            self.EnableSlot(slot);
            return h;
         }

         LglsError("Shouldn't be reached, ever");
         return {};
      }
   };
}

#undef ThisCom
