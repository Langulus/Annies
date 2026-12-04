///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "Heap-Movable.hpp"


namespace Langulus::Annies::Component
{
   ///                                                                        
   /// Interfaces a heap. Adds a member that points to the heap memory.       
   /// The heap is not allowed to move on reallocation.                       
   ///   @tparam INITIAL_SIZE the initial size (in elements). Used in hashed  
   ///      containers in order to control hash table size. If 0, the heap    
   ///      will use reflected type properties only.                          
   ///   @tparam GROWTH_FACTOR growth factor on reallocation. Used in hashed  
   ///      containers in order to control hash table growth on reallocation. 
   ///      If 0, the heap will grow according to reflected type properties.  
   ///   @tparam ENTRY0 the first entry                                       
   ///   @tparam ENTRYN optional extensions that include more data into       
   ///      the heap allocation. Each ID must correspond to a matching type   
   ///      component ID. Each entry also allows for pointer customization,   
   ///      including support for packed pointers.                            
   ///   @attention this component will allocate an additional silent byte    
   ///      if container is CT::NullTerminated.                               
   template<unsigned INITIAL_SIZE, unsigned GROWTH_FACTOR, CT::HeapEntry ENTRY0, CT::HeapEntry...ENTRYN>
   struct HeapImmovable : HeapMovable<INITIAL_SIZE, GROWTH_FACTOR, ENTRY0, ENTRYN...> {
      /// Refers back to this particular component instance through the       
      /// deduced 'this'. Just for convenience. It is #undef-ed at the end of 
      /// this file.                                                          
      #define ThisCom self.HeapImmovable<INITIAL_SIZE, GROWTH_FACTOR, ENTRY0, ENTRYN...>
      using Base         = HeapMovable<INITIAL_SIZE, GROWTH_FACTOR, ENTRY0, ENTRYN...>;
      using Id           = typename Base::Id;
      using HeapProvider = typename Base::HeapProvider;

      /// We have two pointers in the heap, that point to the previous        
      /// and next container of type SELF, for chaining multiple immovable    
      /// memory pages.                                                       
      struct Page {
         void* prev;
         void* next;
         Allocation* nextAllocation;
      };
      using HeapRequest  = Page;

      static constexpr unsigned InitialSize   = INITIAL_SIZE;
      static constexpr unsigned GrowthFactor  = GROWTH_FACTOR;
      static constexpr bool     Reallocatable = true;
      static constexpr bool     ImmovableHeap = true;

   protected:
      LglsComIterationOperators(friend);
      LglsComReserveEmergent(friend);
      LglsComInsertion(friend);
      LglsComMerging(friend);
      LglsComAssignment(friend);
      LglsComEmplacement(friend);
      LglsComConversion(friend);
      LglsComOwnershipEmergent(friend);

      /// Get the page pointers                                               
      template<Cid SID = Id::First, class SELF>
      constexpr auto* GetPages(this SELF&& self) noexcept {
         return self.template AccessHeap<HeapImmovable, SID>();
      }

      /// MARK: AllocateMore                                                  
      /// Allocate a number of elements, relying on the type of the container 
      ///   @attention assumes container is typed                             
      ///   @attention works on all relevant dimensions at once               
      ///   @attention may allocate an additional element if the container    
      ///      is CT::NullTerminated                                          
      ///   @param elements number of elements to allocate                    
      template<Cid SID = Id::First, CT::Container C>
      void AllocateMore(this C& self, size_t elements) {
         static_assert(not CT::Handle<C>, "Handles aren't allowed to reallocate");
         LglsAssumeDev(elements > self.GetCount(), "Bad element count");
         const auto al = DecvqAllCast(self.template GetAllocation<SID>());

         if (not al) {
            //                                                          
            // Allocate a fresh set of elements locally                 
            ThisCom::AllocateFresh(elements);
            return;
         }

         // If reached, then we need a new page. We're not allowed to   
         // reallocate in place, because heap is not allowed to move.   
         static_assert(C::InitialSize and C::GrowthFactor);
         size_t total = C::InitialSize;
         size_t growth = C::InitialSize;
         size_t previousTotal = 0;
         Page* last_page = self.GetPages();
         C* last_container = &self;
         while (last_page->next and elements > total) {
            previousTotal = total;
            last_container = static_cast<C*>(last_page->next);
            last_page = last_container->GetPages();
            growth *= C::GrowthFactor;
            total += growth;
         }
         elements = total;
         
         if (last_page->next) {
            // The desired amount is already allocated                  
            return;
         }

         // Time to allocate a new page                                 
         #if LANGULUS_FEATURE(MANAGED_MEMORY)
            auto new_allocation = Allocator::Allocate(MetaDataOf<Decay<C>>(), pot_t(Roof2(sizeof(C))));
         #else
            auto new_allocation = Allocator::Allocate(pot_t(alignof(C)), pot_t(Roof2(sizeof(C))));
         #endif
         LglsAssert(new_allocation, "Out of memory");
         auto* new_page = new (new_allocation->GetBlockStart()) C {};
         try {
            new_page->AllocateFresh(total - previousTotal);
         }
         catch (...) {
            new_page->~C();
            Allocator::Deallocate(new_allocation);
            throw;
         }
         new_page->GetPages()->prev = last_container;
         last_page->next = new_page;
         last_page->nextAllocation = new_allocation;
      }

      /// MARK: AllocateLess                                                  
      /// Shrink the block, depending on currently reserved	elements.         
      /// Initialized elements on the back will be destroyed.                 
      /// When MANAGED_MEMORY is enabled we have a strong guarantee that      
      /// allocations never move when shrinking.                              
      ///   @attention works on all relevant dimensions at once               
      ///   @attention designed for linearly allocated containers only        
      ///   @param desiredReserve number of elements to reserve               
      template<Cid SID = Id::First, CT::IndexedLinearly C>
      void AllocateLess(this C& self, size_t const desiredReserve) {
         static_assert(not CT::Handle<C>,
            "Handles aren't allowed to reallocate");
         static_assert(CT::ContainsMany<C>,
            "This makes sense to be called only by containers that support many elements");

         const auto al = DecvqAllCast(self.template GetAllocation<SID>());
         if (not al) {
            //                                                          
            // We have to branch out                                    
            const C backup {Abandon{self}};
            if_available(self.DisableDisowned());
            ThisCom::AllocateFresh(desiredReserve);

            // Reinsert only the relevant items                         
            auto to = self.GetHandle();
            try {
               backup.Apply([&to](auto& from) {
                  Id::ForEach([&]<Cid D>{
                     to.template EmplaceWithIntent<D>(Refer(from)); //TODO won't work for maps/sets
                  });
                  ++to;
               });
            }
            catch (...) {
               self.SetCountInner(to - self.GetHandle());
               throw;
            }

            if constexpr (CT::Contiguous<C>) {
               self.SetCountInner(backup.GetCount() < desiredReserve
                  ? backup.GetCount()
                  : desiredReserve
               );
            }
            else self.SetCountInner(backup.GetCount());
            return;
         }

         LglsAssumeDev(desiredReserve <= self.GetReserved(),
            "Can't shrink allocation using more elements");
         LglsAssumeDev(al->GetUses() == 1,
            "Can't reuse memory of a block used from multiple places");

         if (self.GetCount() > desiredReserve) {
            auto temp = self.SelectInner(desiredReserve);
            temp.template Free<false>();
            if_available(self.SetCountInner(desiredReserve));
         }

         const auto request = ThisCom::RequestHeap(desiredReserve + size_t(CT::NullTerminated<C>));
         if (self.GetReserved() == request.mReserved)
            return;
      
         // Memory doesn't move, but reserved count changed so all      
         // HeapRequests which are PerElement need to be moved around   
         // _before_ we restrict the memory!                            
         self.RemapAllHeapRequests(request.mReserved);
   
         if (request.mTotalBytes <= al->GetSize()) {
            return;
         }

         #if LANGULUS_FEATURE(MANAGED_MEMORY)
            self.template SetAllocationInner<SID>(
               Allocator::Reallocate(self.template GetType<SID>(), request.mTotalBytes, al)
            );
         #else
            self.template SetAllocationInner<SID>(
               Allocator::Reallocate(request.mTotalBytes, al)
            );
         #endif
      }

      /// MARK: BranchOut                                                     
      ///   Immovable heaps _never_ branch-out! They are the only ones capable
      /// of being modified from multiple places at once.                     
      ///   All this does is fresh allocation if heap hasn't been allocated   
      /// yet, or reallocate using new pages, if more space is required.      
      template<Cid SID = Id::First, CT::Container C>
      void BranchOut(this C& self, size_t newReserve) {
         if (self.IsEmpty()) {
            // Empty - do a fresh allocation                            
            ThisCom::AllocateFresh(newReserve);
            return;
         }

         // No need to branch out - reuse the current allocation        
         // unless container was disowned                               
         ThisCom::AllocateMore(newReserve);
      }

      /// This method is called upon allocation to nullify pages              
      constexpr void ConstructHeapRequestGlobal(this auto& self) noexcept {
         auto pages = ThisCom::GetPages();
         pages->next = nullptr;
         pages->prev = nullptr;
         pages->nextAllocation = nullptr;
      }

   public:
      template<CT::Container C>
      void ReleaseLinkedPages(this C& self) {
         if (not self.template GetAllocation<Id::First>())
            return;

         auto* links = self.GetPages();
         while (links->next) {
            auto* page = static_cast<C*>(links->next);
            auto* allocation = links->nextAllocation;
            auto* nextLinks = page->GetPages();
            links->next = nextLinks->next;
            links->nextAllocation = nextLinks->nextAllocation;
            nextLinks->next = nullptr;
            nextLinks->nextAllocation = nullptr;
            page->~C();
            Allocator::Deallocate(allocation);
         }
      }

      template<CT::Container C>
      void ReparentLinkedPages(this C& self) {
         if (not self.template GetAllocation<Id::First>())
            return;
         auto* links = self.GetPages();
         if (links->next)
            static_cast<C*>(links->next)->GetPages()->prev = &self;
      }

      /// Get a handle from a pointer to an element                           
      template<CT::Container C>
      auto GetHandleFromPointer(this C&& self, CT::Sparse auto ptr) -> DecideHandle<C> {
         const auto memory_start = ThisCom::GetRaw();
         if (ptr < memory_start)
            return {};

         //TODO ptr may be in one of the cascades, this is immovable heap after all
         const auto memory_end = ThisCom::GetRawReserveEnd();
         if (ptr >= memory_end)
            return {};

         size_t offset;
         if constexpr (CT::TypeErased<C>) {
            offset = reinterpret_cast<uint8_t const*>(ptr)
                   - static_cast<uint8_t const*>(memory_start);
            offset /= self.GetStride();
         }
         else offset = ptr - memory_start;

         return self.GetHandle() + offset;
      }

      /// Check if a pointer is owned by this heap                            
      ///   @attention if part of a non-linear container, this will return    
      ///      true even for non-initialized elements!                        
      template<CT::Container C>
      bool Owns(this C const& self, CT::Sparse auto ptr) noexcept {
         if (ptr < ThisCom::GetRaw())
            return false;

         if (ptr >= ThisCom::GetRawReserveEnd())
            return false;

         //TODO ptr may be in one of the pages, this is immovable heap after all
         return true;
      }
   };

   #undef ThisCom
}
