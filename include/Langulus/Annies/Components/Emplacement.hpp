///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "../Container.hpp"
#include <Langulus/CT/Describable.hpp>
#include <Langulus/CT/Defaultable.hpp>
#include <Langulus/CT/Index.hpp>
#include <Langulus/CT/Akin.hpp>
#include <Langulus/Allocator.hpp>


namespace Langulus::Annies
{
   using DMeta = RTTI::DMeta;
}

namespace Langulus::Annies::Component
{
   enum class AllocationStrategy {
      DontAllocate,
      FreshAllocate,
      Reallocate,
      FreshAllocateAllIndirections
   };

   ///                                                                        
   /// Adds public emplacement methods.                                       
   /// Unlike insertion, emplacement reuses the same memory space and         
   /// guarantees that nothing moves around.                                  
   ///   @tparam ID the data provider we're emplacing into                    
   ///   @tparam SHARED other providers that share emplacement behavior       
   template<Cid ID, Cid...SHARED>
   struct Emplacement {
      /// Refers back to this particular component instance through the       
      /// deduced 'this'. Just for convenience. It is #undef-ed at the end of 
      /// this file.                                                          
      #define ThisCom self.Emplacement<ID, SHARED...>

      using CTTI_Component = Yup;
      using CTTI_ReflectAs = void;
      using Id             = Values<ID, SHARED...>;

      static constexpr int  ComponentPrecedence = 3000;
      static constexpr bool Shared = sizeof...(SHARED) > 0;
      template<Cid SID>
      static constexpr bool Relevant = Id::template Contains<SID>;

      /// MARK: Public                                                        
      /// Generic emplacement that constructs/overwrites specific element.    
      /// Any overwritten element will be dereferenced/destroyed first.       
      ///   @tparam E Sets the type of the container if empty. Ignored if     
      ///      container is statically-typed.                                 
      ///   @param at The index at which to emplace                           
      ///   @param arguments Constructor arguments for initializing an        
      ///      element. If C is type-erased, argument must be Describe.       
      ///   @return a reference or handle to the newly created element        
      template<class E = void, Cid SID = ID, CT::ContainsMany C, class...A> 
      auto EmplaceAt(this C& self, CT::Index auto&& at, A&&...arguments)
      -> DecideHandle<C> requires (Relevant<SID> and CT::IndexedLinearly<C>) {
         auto handle = self.GetHandle() + self.SimplifyIndex(LglsFwd(at));
         handle.template Emplace<E, SID>(LglsFwd(arguments)...);
         return handle;
         //DecidePick<C> pick = self.template AsAt<DecidePick<C>, SID>(LglsFwd(at));
         //pick.template Emplace<E, SID>(LglsFwd(arguments)...);
         //return pick;
      }

      /// Generic emplacement that constructs/overwrites the first element.   
      /// Any overwritten element will be dereferenced/destroyed first.       
      /// Designed for heap-allocated containers.                             
      ///   @tparam E Sets the type of the container if empty. Ignored if     
      ///      container is statically-typed.                                 
      ///   @param arguments Constructor arguments                            
      ///   @return a reference or handle to the newly created element        
      template<class E = void, Cid SID = ID, CT::Container C, class...A> //TODO its not clear whether Emplace works on all dimensions or not - figure it out
      auto Emplace(this C& self, A&&...arguments)
      -> DecideHandle<C> requires (Relevant<SID> and CT::HeapAllocated<C>) {
         auto a = self.template GetAllocation<SID>();
         const auto originalAllocation = a;
         auto rollbackFreshAllocation = [&] {
            if (const auto allocation = self.template GetAllocation<SID>();
                allocation and allocation != originalAllocation)
               Allocator::Deallocate(DecvqAllCast(allocation));
            self.ResetAllAllocations();
            self.ResetState();
            if_available(self.SetHashInner(1));
         };

         if (not a) {
            // No ownership, just fresh-allocate                        
            try {
               if constexpr (sizeof...(arguments) > 0)
                  ThisCom::template EmplaceConstruct<SID, AllocationStrategy::FreshAllocate, E>(LglsFwd(arguments)...);
               else
                  ThisCom::template EmplaceDefault<SID, AllocationStrategy::FreshAllocate, E>();
            }
            catch (...) {
               rollbackFreshAllocation();
               throw;
            }
         }
         else if (self.IsEmpty()) {
            // The container is empty, but an allocation is available   
            if (a->GetUses() != 1) {
               // We're not the only owner of this memory.              
               // We have to branch off with a fresh allocation.        
               DecvqAllCast(a)->AddRef(-1);

               try {
                  if constexpr (sizeof...(arguments) > 0)
                     ThisCom::template EmplaceConstruct<SID, AllocationStrategy::FreshAllocate, E>(LglsFwd(arguments)...);
                  else
                     ThisCom::template EmplaceDefault<SID, AllocationStrategy::FreshAllocate, E>();
               }
               catch (...) {
                  rollbackFreshAllocation();
                  throw;
               }
            }
            else {
               // Emplace a new element on the first position.          
               // We're allowed to reuse the memory.                    
               if constexpr (sizeof...(arguments) > 0)
                  ThisCom::template EmplaceConstruct<SID, AllocationStrategy::Reallocate, E>(LglsFwd(arguments)...);
               else
                  ThisCom::template EmplaceDefault<SID, AllocationStrategy::Reallocate, E>();
            }
         }
         else {
            // The container is not empty                               
            if (a->GetUses() != 1) {
               // We're not the only owner of this memory.              
               // We have to branch off with a fresh allocation.        
               self.Free();

               try {
                  if constexpr (sizeof...(arguments) > 0)
                     ThisCom::template EmplaceConstruct<SID, AllocationStrategy::FreshAllocate, E>(LglsFwd(arguments)...);
                  else
                     ThisCom::template EmplaceDefault<SID, AllocationStrategy::FreshAllocate, E>();
               }
               catch (...) {
                  rollbackFreshAllocation();
                  throw;
               }
            }
            else {
               // We're allowed to reuse the memory.                    
               // Need to destroy and overwrite only the first element. 
               auto item = self.GetHandle();
               item.template Free<false>();
               if_available(item.ResetAllEntries());
               //TODO clear the correspnding hash table spot?

               // Emplace a new element on the first position.          
               // Any state change is forbidden - container is full.    
               try {
                  if constexpr (sizeof...(arguments) > 0)
                     ThisCom::template EmplaceConstruct<SID, AllocationStrategy::DontAllocate, E>(LglsFwd(arguments)...);
                  else
                     ThisCom::template EmplaceDefault<SID, AllocationStrategy::DontAllocate, E>();
               }
               catch (...) {
                  // If emplacement fails, we are forced to destroy     
                  // all remaining elements as well.                    
                  if constexpr (CT::ContainsMany<C>) {
                     item += 1;
                     const auto itemsEnd = self.GetHandle() + self.GetCount();
                     while (item != itemsEnd) {
                        item.template Free<false>();
                        //item.template DestroyElement<true, SID>();
                        ++item;
                     }
                  }

                  Allocator::Deallocate(DecvqAllCast(a));
                  self.ResetAllAllocations();
                  throw;
               }
            }
         }

         // Return a reference/handle to the newly emplaced element     
         //return self.template As<Deref<DecidePick<C>>, SID>();
         return self.GetHandle();
      }

      /// Generic emplacement that constructs/overwrites the first element.   
      /// Any overwritten element will be dereferenced/destroyed first.       
      /// Designed for stack-allocated containers.                            
      ///   @tparam E Sets the type of the container if empty. Ignored if     
      ///      container is statically-typed.                                 
      ///   @param arguments Constructor arguments                            
      ///   @return a reference or handle to the newly created element        
      template<class E = void, Cid SID = ID, CT::Container C, class...A> //TODO its not clear whether Emplace works on all dimensions or not - figure it out
      auto Emplace(this C& self, A&&...arguments)
      -> DecideHandle<C> requires (Relevant<SID> and not CT::HeapAllocated<C>) {
         // Need to destroy and overwrite only the first element.       
         auto item = self.GetHandle();
         item.template Free<false>();
         if_available(item.ResetAllEntries());
         //TODO clear the correspnding hash table spot?

         // Emplace a new element on the first position.                
         // Any state change is forbidden - container is full.          
         try {
            if constexpr (sizeof...(arguments) > 0)
               ThisCom::template EmplaceConstruct<SID, AllocationStrategy::DontAllocate, E>(LglsFwd(arguments)...);
            else
               ThisCom::template EmplaceDefault<SID, AllocationStrategy::DontAllocate, E>();
         }
         catch (...) {
            // If emplacement fails, we are forced to destroy           
            // all remaining elements as well.                          
            if constexpr (CT::ContainsMany<C>) {
               item += 1;
               const auto itemsEnd = self.GetHandle() + self.GetCount();
               while (item.GetRaw() != itemsEnd.GetRaw()) {
                  item.template Free<false>();
                  ++item;
               }
            }
            
            throw;
         }

         return self.GetHandle();
      }

      /// Generic emplacement that constructs/overwrites the first element.   
      /// Any overwritten element will be dereferenced/destroyed first.       
      /// Designed for stack-allocated containers. Unlike Emplace, this       
      /// allocate all levels of indirection and forward the arguments to     
      /// the densest element constructor.                                    
      ///   @tparam E sets the type of the container if empty. Ignored if     
      ///      container is statically-typed. E can have as many indirections 
      ///      as you like.                                                   
      ///   @param arguments constructor arguments                            
      ///   @return a reference or handle to the newly created element        
      ///   @attention works only for one-dimensional containers              
      template<class E = void, Cid SID = ID, CT::Container C, class...A>
      auto New(this C& self, A&&...arguments) -> DecideHandle<C>
      requires (Relevant<SID> and not CT::HeapAllocated<C> and not Shared) {
         // Need to destroy and overwrite only the first element.       
         using T = Tif<::std::is_void_v<E>, TypeOf<C, SID>, E>;
         auto item = self.GetHandle();
         item.template Free<false>();
         if_available(item.ResetAllEntries());
         //TODO clear the correspnding hash table spot?

         // Emplace a new element on the first position.                
         // Any state change is forbidden - container is full.          
         try { ThisCom::Instantiate<T, SID>(LglsFwd(arguments)...); }
         catch (...) {
            // If emplacement fails, we are forced to destroy           
            // all remaining elements as well.                          
            if constexpr (CT::ContainsMany<C>) {
               item += 1;
               const auto itemsEnd = self.GetHandle() + self.GetCount();
               while (item != itemsEnd) {
                  item.template Free<false>();
                  ++item;
               }
            }
            
            throw;
         }

         return self.GetHandle();
      }

   protected:
      /// MARK: Protected                                                     
      LglsComHeapMovable(friend);
      LglsComInsertion(friend);
      LglsComMerging(friend);
      LglsComIndexedCommonHashed(friend);
      
      template<CT::Handle, CT::Handle> friend struct THandlePair;
      template<CT::NotVoid> friend struct THive;

      /// Clone the 'rhs'.                                                    
      /// Assumes all indirections are ordinary pointers, and is thus faster. 
      ///   @attention works in one dimension at a time!                      
      template<Cid SID = ID, CT::Container C, CT::NoIntent IT> requires Relevant<SID>
      void EmplaceByCloningStandardPointers(this C& self, IT const& rhs) {
         constexpr bool has_entries = requires { self.template GetEntriesInner<SID>(); };
         [[maybe_unused]] DMeta T;
         // If T is Text**, then dst/src are Text***                    
         void** dst = static_cast<void**>(self.template GetRawVoid<SID>());
         void** src;
         
         if constexpr (CT::Handle<IT>) {
            if constexpr (CT::TypeErased<C> or CT::TypeErased<IT>) {
               T = rhs.template GetType<SID>();
               LglsAssumeDev(self.template IsSame<SID>(T), "Type mismatch");               
            }
            else static_assert(Same<TypeOf<C, SID>, TypeOf<IT, SID>>, "Type mismatch");
            src = static_cast<void**>(rhs.template GetRawVoid<SID>());
         }
         else {
            if constexpr (CT::TypeErased<C>) {
               LglsAssumeDev((self.template IsSame<IT, SID>()), "Type mismatch");
               T = self.template GetType<SID>();
            }
            else static_assert(Same<TypeOf<C, SID>, IT>, "Type mismatch");   
            src = static_cast<void**>(const_cast<void*>(static_cast<const void*>(&rhs)));
         }

         if constexpr (CT::TypeErased<C>) {
            size_t const indirects = T.GetIndirections();
            if (indirects > 0) {
               // Allocate the origin first                             
               const auto originT = T.GetOrigin();
               #if LANGULUS_FEATURE(MANAGED_MEMORY)
                  const auto cloned_origin = Allocator::Allocate(
                     originT,
                     pot_t(Roof2(originT.GetSize()))
                  );
               #else
                  const auto cloned_origin = Allocator::Allocate(
                     originT.GetAlignment(),
                     pot_t(Roof2(originT.GetSize()))
                  );
               #endif
               LglsAssert(cloned_origin, "Out of memory");

               // If T is Text**, ent is Allocation*[2]                 
               [[maybe_unused]] Allocation const* const* ent;
               if constexpr (has_entries)
                  ent = self.template GetEntriesInner<SID>();
               
               if (indirects > 1) {
                  // Allocate multiple indirections                     
                  // If T is Text**, we allocate one intermediate ptr   
                  #if LANGULUS_FEATURE(MANAGED_MEMORY)
                     const auto cloned_ptrs = Allocator::Allocate(
                        T.GetDecvqAll(),
                        pot_t(Roof2(T.GetSize() * (indirects - 1)))
                     );
                  #else
                     const auto cloned_ptrs = Allocator::Allocate(
                        T.GetAlignment(),
                        pot_t(Roof2(T.GetSize() * (indirects - 1)))
                     );
                  #endif
                  
                  if (not cloned_ptrs) {
                     Allocator::Deallocate(cloned_origin);
                     LglsError("Out of memory");
                     return;
                  }
                  
                  cloned_ptrs->AddRef(indirects - 2);

                  // Given dst being Text***, we have:                  
                  //    *dst = cloned_ptrs                              
                  //   **dst = cloned_origin                            
                  //  ***dst = ***src                                   
                  void** ptr = static_cast<void**>(static_cast<void*>(cloned_ptrs->GetBlockStart()));
                  *dst = ptr;

                  if constexpr (has_entries)
                     DecvqAllCast(*ent) = cloned_ptrs;

                  T = T.GetDeptr();

                  do {
                     // Chain all intermediate pointers                 
                     src = static_cast<void**>(*src);
                     dst = static_cast<void**>(*dst);
                     T = T.GetDeptr();
                     *dst = dst + 1;

                     if constexpr (has_entries) {
                        ++ent;
                        DecvqAllCast(*ent) = cloned_ptrs;
                     }
                  }
                  while (T.IsSparse());
               }
               else T = T.GetDeptr();

               // The last indirection points to the cloned origin      
               *dst = cloned_origin->GetBlockStart();
               src = static_cast<void**>(*src);
               dst = static_cast<void**>(*dst);

               if constexpr (has_entries)
                  DecvqAllCast(*ent) = cloned_origin;
            }

            // Finally, clone inside the allocated origin               
            T.GetCloneConstructor()(src, dst);
         }
         else {
            //                                                          
            // Both sides are statically-typed and we can benefit       
            // from a lot of compile-time optimizations.                
            using T = TypeOf<C, SID>;
            constexpr size_t indirects = IndirectsOf<T>;
            if constexpr (indirects > 0) {
               // Clone the origin first                                
               using originT = Decay<T>;
               #if LANGULUS_FEATURE(MANAGED_MEMORY)
                  const auto cloned_origin = Allocator::Allocate(
                     MetaDataOf<originT>(),
                     pot_t(Roof2(sizeof(originT)))
                  );
               #else
                  const auto cloned_origin = Allocator::Allocate(
                     pot_t(alignof(originT)),
                     pot_t(Roof2(sizeof(originT)))
                  );
               #endif
               LglsAssert(cloned_origin, "Out of memory");
               [[maybe_unused]] Allocation const* const* ent;
               if constexpr (has_entries)
                  ent = self.template GetEntriesInner<SID>();

               if constexpr (indirects > 1) {
                  // Multiple indirections                              
                  #if LANGULUS_FEATURE(MANAGED_MEMORY)
                     const auto cloned_ptrs = Allocator::Allocate(
                        MetaDataOf<DecvqAll<T>>(),
                        pot_t(Roof2(sizeof(T) * (indirects - 1)))
                     );
                  #else
                     const auto cloned_ptrs = Allocator::Allocate(
                        pot_t(alignof(T)),
                        pot_t(Roof2(sizeof(T) * (indirects - 1)))
                     );
                  #endif
                  
                  if (not cloned_ptrs) {
                     Allocator::Deallocate(cloned_origin);
                     LglsError("Out of memory");
                  }
                  cloned_ptrs->AddRef(indirects - 2);

                  // Given dst being Text***, we have:                  
                  //    *dst = cloned_ptrs                              
                  //   **dst = cloned_origin                            
                  //  ***dst = ***src                                   
                  void** ptr = static_cast<void**>(static_cast<void*>(cloned_ptrs->GetBlockStart()));
                  *dst = ptr;
                  if constexpr (has_entries)
                     DecvqAllCast(*ent) = cloned_ptrs;

                  ForEachIndirection<Deptr<T>>([&src, &dst, &ent, &cloned_ptrs] {
                     // Chain all intermediate pointers                 
                     src = static_cast<void**>(*src);
                     dst = static_cast<void**>(*dst);

                     *dst = dst + 1;

                     if constexpr (has_entries) {
                        ++ent;
                        DecvqAllCast(*ent) = cloned_ptrs;
                     }
                  });
               }
               
               // The last indirection points to the cloned origin      
               *dst = cloned_origin->GetBlockStart();
               src = static_cast<void**>(*src);
               dst = static_cast<void**>(*dst);
               if constexpr (has_entries)
                  DecvqAllCast(*ent) = cloned_origin;
            }

            IntentNew(dst, Clone(*static_cast<Decay<T>*>(static_cast<void*>(src))));
         }
      }

      /// Instantiate E with the provided arguments, by allocating all        
      /// indirection layers on the way.                                      
      /// Assumes all indirections are ordinary pointers, and is thus faster. 
      ///   @attention works in one dimension at a time!                      
      template<class E, Cid SID = ID, CT::Container C> requires Relevant<SID>
      void Instantiate(this C& self, auto&&...args) {
         constexpr bool has_entries = requires { self.template GetEntriesInner<SID>(); };
         // If T is Text**, then dst/src are Text***                    
         void** dst = static_cast<void**>(self.template GetRawVoid<SID>());

         //                                                             
         // Both sides are statically-typed and we can benefit          
         // from a lot of compile-time optimizations.                   
         using T = TypeOf<C, SID>;
         if constexpr (CT::TypeErased<C>)
            LglsAssumeDev((self.template IsSame<E, SID>()), "Type mismatch");
         else
            static_assert(Same<T, E>, "Type mismatch");
            
         constexpr size_t indirects = IndirectsOf<T>;
         if constexpr (indirects > 0) {
            *dst = nullptr;
            using originT = Decay<T>;
            #if LANGULUS_FEATURE(MANAGED_MEMORY)
               const auto cloned_origin = Allocator::Allocate(
                  MetaDataOf<originT>(),
                  pot_t(Roof2(sizeof(originT)))
               );
            #else
               const auto cloned_origin = Allocator::Allocate(
                  pot_t(alignof(originT)),
                  pot_t(Roof2(sizeof(originT)))
               );
            #endif
            LglsAssert(cloned_origin, "Out of memory");
            [[maybe_unused]] Allocation const* const* ent;
            if constexpr (has_entries)
               ent = self.template GetEntriesInner<SID>();

            Allocation* cloned_ptrs = nullptr;
            if constexpr (indirects > 1) {
               #if LANGULUS_FEATURE(MANAGED_MEMORY)
                  cloned_ptrs = Allocator::Allocate(
                     MetaDataOf<DecvqAll<T>>(),
                     pot_t(Roof2(sizeof(T) * (indirects - 1)))
                  );
               #else
                  cloned_ptrs = Allocator::Allocate(
                     pot_t(alignof(T)),
                     pot_t(Roof2(sizeof(T) * (indirects - 1)))
                  );
               #endif
               
               if (not cloned_ptrs) {
                  Allocator::Deallocate(cloned_origin);
                  LglsError("Out of memory");
               }
            }

            try {
               new (cloned_origin->GetBlockStart()) originT {LglsFwd(args)...};
            }
            catch (...) {
               if (cloned_ptrs)
                  Allocator::Deallocate(cloned_ptrs);
               Allocator::Deallocate(cloned_origin);
               throw;
            }

            if constexpr (indirects > 1) {
               cloned_ptrs->AddRef(indirects - 2);
               // Given dst being Text***, we have:                     
               //    *dst = cloned_ptrs                                 
               //   **dst = cloned_origin                               
               //  ***dst = ***src                                      
               void** ptr = static_cast<void**>(static_cast<void*>(cloned_ptrs->GetBlockStart()));
               *dst = ptr;
               if constexpr (has_entries)
                  DecvqAllCast(*ent) = cloned_ptrs;

               ForEachIndirection<Deptr<T>>([&dst, &ent, &cloned_ptrs] {
                  // Chain all intermediate pointers                    
                  dst = static_cast<void**>(*dst);

                  *dst = dst + 1;

                  if constexpr (has_entries) {
                     ++ent;
                     DecvqAllCast(*ent) = cloned_ptrs;
                  }
               });
            }
            
            // The last indirection points to the cloned origin         
            *dst = cloned_origin->GetBlockStart();
            if constexpr (has_entries)
               DecvqAllCast(*ent) = cloned_origin;
         }
         else
            new (dst) Decay<T> {LglsFwd(args)...};
      }

   #if LANGULUS_FEATURE(MANAGED_MEMORY)
      /// Clone the 'rhs'.                                                    
      /// This is a more generic approach that is considerably slower.        
      ///   @attention Works in one dimension at a time!                      
      //TODO could benefit from static optimization                           
      template<Cid SID = ID, CT::Container C, CT::NoIntent IT> requires Relevant<SID>
      void EmplaceByCloningCustomPointers(this C& self, IT const& rhs) {
         /*static_assert(CT::ContainsOne<C>,
            "Emplacing only first element in a container with many. "
            "GetHandle() first?"
         );*/

         void const* src_origin;         
         if constexpr (CT::Handle<IT>) {
            if constexpr (CT::TypeErased<C> or CT::TypeErased<IT>)
               LglsAssumeDev(self.template IsSame<SID>(rhs.template GetType<SID>()), "Type mismatch");
            else
               static_assert(Same<TypeOf<C, SID>, TypeOf<IT, SID>>, "Type mismatch");
            
            src_origin = rhs.template GetDense<SID>().data;//.GetRaw();
         }
         else {
            if constexpr (CT::TypeErased<C>)
               LglsAssumeDev((self.template IsSame<IT, SID>()), "Type mismatch");
            else
               static_assert(Same<TypeOf<C, SID>, IT>, "Type mismatch");
            
            src_origin = static_cast<const void*>(&DenseCast(rhs));
         }

         // Clone the origin first                                      
         const DMeta T = self.template GetType<SID>();
         auto indirections = T.GetIndirections();

         if (indirections) {
            // Containing sparse data                                   
            DMeta prev_type = T.GetDeptr(indirections - 1);
            DMeta type = T.GetOrigin();
            auto cloned = Allocator::AllocatePackedInner(
               prev_type.GetPointerSpecification(),
               type, pot_t(Roof2(type.GetSize()))
            );
            LglsAssert(cloned, "Out of memory");

            type.GetCloneConstructor()(
               const_cast<void*>(src_origin),
               cloned->GetBlockStart()
            );
            --indirections;

            // Then clone all indirection layers in reverse order       
            [[maybe_unused]] EntryPtr entries;
            if constexpr (CT::OwnedDeep<C>) {
               entries = self.template GetEntriesInner<SID>();
               DecvqAllCast(entries[indirections]) = cloned;
            }
         
            auto next_pointer = cloned->GetBlockStartPacked(prev_type.GetPointerSpecification());
            while (indirections) {
               type = prev_type;
               prev_type = T.GetDeptr(indirections - 1);
               cloned = Allocator::AllocatePackedInner(
                  prev_type.GetPointerSpecification(),
                  type, pot_t(Roof2(type.GetSize()))
               );

               // Chain the pointers                                    
               memcpy(cloned->GetBlockStart(), &next_pointer, type.GetSize());
               next_pointer = cloned->GetBlockStartPacked(prev_type.GetPointerSpecification());
               --indirections;

               // Save the new indirection allocation                   
               if constexpr (CT::OwnedDeep<C>) {
                  DecvqAllCast(entries[indirections]) = cloned;
               }
            }

            // The final indirection is stored in mHeap                 
            memcpy(self.template GetRawVoid<SID>(), &next_pointer, T.GetSize());
         }
         else {
            // Containing dense data                                    
            T.GetCloneConstructor()(
               const_cast<void*>(src_origin),
               self.template GetRawVoid<SID>()
            );
         }
      }
   #endif

      /// Emplace on top of the first element using describe-construction     
      ///   @attention Assumes destination memory has been preallocated,      
      ///      including all levels of indirection.                           
      ///   @attention Does not modify any container state.                   
      ///   @attention This overwrites previous handle without dereferencing  
      ///      it and without destroying anything.                            
      ///   @attention Works in one dimension at a time!                      
      ///   @param intent the descriptor, wrapped in Describe intent          
      template<Cid SID = ID, CT::Container C> requires Relevant<SID>
      void EmplaceWithIntent(this C&& self, Describe&& intent) {
         LglsAssumeDev(self.template GetRaw<SID>(), "Invalid heap");
         LglsAssumeDev(self.template IsTyped<SID>(), "Invalid type");

         // Describe-construct an element                               
         void* const dst = self.template GetRawVoid<SID>();
         if constexpr (CT::TypeErased<C>) {
            const auto T = self.template GetType<SID>();
            const auto describe = T.GetDescribeConstructor();
            LglsAssert(describe,
               "Contained type is not describe-constructible: ", T);
            describe(dst, LglsFwd(intent));
         }
         else {
            using T = TypeOf<C, SID>;
            new (dst) T (LglsFwd(intent));
         }
      }

      /// Emplace on top of the first element using an intent                 
      ///   @attention Assumes destination memory has been preallocated,      
      ///      including all levels of indirection.                           
      ///   @attention Does not modify any container state.                   
      ///   @attention This overwrites previous handle without dereferencing  
      ///      it and without destroying anything.                            
      ///   @attention Works in one dimension at a time!                      
      ///   @param intent constructor argument. If this container             
      ///      is statically typed, this can be any constructor argument,     
      ///      otherwise it has to be an instance of the contained type.      
      template<Cid SID = ID, CT::Container C, CT::Intent I> requires Relevant<SID>
      void EmplaceWithIntent(this C&& self, I&& intent) {
         /*static_assert(CT::ContainsOne<C>,
            "Emplacing only first element in a container with many. "
            "GetHandle() first?"
         );*/
         using IT = Decvq<Deref<Deint<I>>>;
         LglsAssumeDev(self.template GetRaw<SID>(), "Invalid heap");
         LglsAssumeDev(self.template IsTyped<SID>(), "Invalid type");
         decltype(auto) rhs = LglsFwd(intent.what);
         /*static_assert(not CT::Copied<I> or not CT::HeapAllocated<C>,
            "Since this function assumes container has been preallocated, "
            "it makes no sense to copy here unless data is on the stack - "
            "it should be handled outside this call."
         );*/ // this is generally true, but EmplaceWithIntent may be used on assignment, and in those cases this usage is valid

         if constexpr (CT::Cloned<I>) {
            // Clone a handle or element                                
            #if LANGULUS_FEATURE(MANAGED_MEMORY)
               ThisCom::template EmplaceByCloningCustomPointers<SID>(rhs);
            #else
               ThisCom::template EmplaceByCloningStandardPointers<SID>(rhs);
            #endif
         }
         else if constexpr (CT::Handle<IT>) {
            // We're emplacing using a handle, which can be faster due  
            // to carrying allocation data with itself when sparse,     
            // instead of searching for it when having DeepOwnership.   
            // Doesn't matter if managed memory is disabled.            
            // We emplace each dimension separately.                    
            void* const dst = self.template GetRawVoid<SID>();

            if constexpr (CT::TypeErased<C, IT>) {
               //                                                       
               // Either this container or the handle is type-erased    
               auto T = rhs.template GetType<SID>();
               LglsAssumeDev(self.template IsSame<SID>(T), "Type mismatch");
               void* const src = rhs.template GetRawVoid<SID>();

               auto construct = [&] {
                  if constexpr (CT::Moved<I>)
                     return T.GetMoveConstructor();
                  else if constexpr (CT::Abandoned<I>)
                     return T.GetAbandonConstructor();
                  else if constexpr (CT::Referred<I>)
                     return T.GetReferConstructor();
                  else if constexpr (CT::Disowned<I>)
                     return T.GetDisownConstructor();
                  else if constexpr (CT::Copied<I>)
                     return T.GetCopyConstructor();
                  else
                     static_assert(false, "Unrecognized intent");
               }();
               if (construct)
                  construct(src, dst);
               else if (T.IsDense() and T.IsPOD())
                  memcpy(dst, src, T.GetSize());
               else
                  LglsError("Missing reflected constructor for ", T);
            }
            else {
               //                                                       
               // Both sides are statically-typed and we can benefit    
               // from a lot of compile-time optimizations.             
               if constexpr (CT::Typed<C, IT>)
                  static_assert(Same<TypeOf<C, SID>, TypeOf<IT, SID>>, "Type mismatch");
               else
                  LglsAssumeDev(self.template IsSame<SID>(rhs), "Type mismatch");

               using T = Tif<CT::Typed<C>, TypeOf<C, SID>, TypeOf<IT, SID>>;
               if constexpr (CT::Mutable<T> or not I::IsMoved())
                  IntentNew(dst, I::Nest(*rhs.template GetRawAs<T, SID>()));
               else
                  IntentNew(dst, Refer(*rhs.template GetRawAs<T, SID>()));
            }
               
            if_available(self.template EmplaceEntries<SID>(LglsFwd(intent)));
         }
         else {
            void* const dst = self.template GetRawVoid<SID>();

            if constexpr (CT::Typed<C>) {
               using T = TypeOf<C, SID>;
               static_assert(Same<T, IT> or ::std::is_constructible_v<T, IT>,
                  "Type mismatch: " + NameOf<T>() +
                  " is not compatible with " + NameOf<IT>()
               );
            }
            else LglsAssumeDev((self.template IsSame<IT, SID>()), "Type mismatch");

            IntentNew(dst, LglsFwd(intent));

            if_available(self.template EmplaceEntries<SID>(LglsFwd(intent)));
         }
      }
      
      /// Emplace a new default-constructed item at the first position.       
      ///   @attention this overwrites previous handle without dereferencing  
      ///      it, and without destroying anything                            
      ///   @attention doesn't modify count                                   
      ///   @attention works in one dimension at a time! Beware when dealing  
      ///      with multiple dimensions!                                      
      template<Cid SID = ID, AllocationStrategy STRAT = AllocationStrategy::FreshAllocate, class E = void, CT::Container C>
      requires Relevant<SID>
      void EmplaceDefault(this C&& self) {
         static_assert(CT::ContainsOne<C>,
            "Emplacing only first element in a container with many. "
            "GetHandle() first?"
         );

         if constexpr (STRAT == AllocationStrategy::FreshAllocate) {
            if_available(self.ResetState());
         }

         if constexpr (CT::TypeErased<C>) {
            //                                                          
            // This container is type-erased                            
            if constexpr (STRAT != AllocationStrategy::DontAllocate) {
               static_assert(not Shared,
                  "Can't EmplaceDefault one dimension at a time in a "
                  "type-erased container. All types need to be set "
                  "prior to allocating for this to work. You have to "
                  "manually call SetType and AllocateFresh prior to "
                  "calling this function with STRAT == DontAllocate"
               );
   
               if constexpr (CT::NotVoid<E>)
                  self.template SetType<E, SID>();
            }

            if constexpr (CT::NotVoid<E>) {
               // The type we're constructing is statically known       
               static_assert(CT::Defaultable<E>,
                  "Contained type is not default-constructible");
               LglsAssumeDev((self.template IsSame<E, SID>()), "Type mismatch");

               // Allocate if we have to                                
               if constexpr (STRAT == AllocationStrategy::FreshAllocate) {
                  if_available(self.template AllocateFresh<SID>(1));
               }
               else if constexpr (STRAT == AllocationStrategy::Reallocate) {
                  if_available(self.template AllocateMore<SID>(1));
               }

               // Construct the first element                           
               new (self.template GetRaw<SID>()) E {};

               if constexpr (CT::Sparse<E>)
                  if_available(*DecvqAllCast(self.template GetEntriesInner<SID>()) = nullptr); //TODO do we have guarantee that Uses() == 1?
            }
            else {
               // The type we're constructing isn't statically known    
               auto T = self.template GetTypeInner<SID>();
               LglsAssert(T,
                  "Unknown type for default-construction");
               auto constructor = T.GetDefaultConstructor();
               LglsAssert(constructor,
                  "Contained type is not default-constructible");

               // Allocate if we have to. Do it only after we're sure   
               // that construction is possible                         
               if constexpr (STRAT == AllocationStrategy::FreshAllocate) {
                  if_available(self.template AllocateFresh<SID>(1));
               }
               else if constexpr (STRAT == AllocationStrategy::Reallocate) {
                  if_available(self.template AllocateMore<SID>(1));
               }

               // Construct the first element                           
               constructor(self.template GetRaw<SID>());

               if constexpr (requires { self.template GetEntriesInner<SID>(); }) {
                  if (T.IsSparse())
                     *DecvqAllCast(self.template GetEntriesInner<SID>()) = nullptr; //TODO do we have guarantee that Uses() == 1?
               }
            }
         }
         else {
            //                                                          
            // This container is statically-typed. E is ignored.        
            // Allocate if we have to                                   
            if constexpr (STRAT == AllocationStrategy::FreshAllocate) {
               if_available(self.template AllocateFresh<SID>(1));
            }
            else if constexpr (STRAT == AllocationStrategy::Reallocate) {
               if_available(self.template AllocateMore<SID>(1));
            }

            // Construct the first element                              
            using T = TypeOf<C, SID>;
            LglsAssumeDev((self.template IsSame<T, SID>()), "Type mismatch");
            new (self.template GetRaw<SID>()) T {};
            
            if constexpr (CT::Sparse<T>)
               if_available(*self.template GetEntriesInner<SID>() = nullptr);
         }

         // Update count                                                
         if constexpr (STRAT == AllocationStrategy::FreshAllocate) {
            if_available(self.SetCountInner(1));
         }
         else if constexpr (STRAT == AllocationStrategy::Reallocate
         and requires { self.SetCountInner(1); }) {
            if (self.IsEmpty())
               self.SetCountInner(1);
         }

         // Update hash                                                 
         if_available(self.template SetHashInner<SID>(0));
      }

      /// Emplace a new manually constructed item at the first position.      
      /// If zero arguments were provided, this will EmplaceDefault.          
      /// Supports describe-construction and handles.                         
      ///   @attention This overwrites previous handle without dereferencing  
      ///      it, and without destroying anything!                           
      ///   @attention Works in one dimension at a time! Beware when dealing  
      ///      with multiple dimensions!                                      
      template<Cid SID = ID, AllocationStrategy STRAT = AllocationStrategy::FreshAllocate, class E = void, CT::Container C, class...A>
      requires Relevant<SID>
      void EmplaceConstruct(this C& self, A&&...arguments) {
         static_assert(sizeof...(A) > 0,
            "No arguments - use EmplaceDefault instead");

         if constexpr (STRAT == AllocationStrategy::FreshAllocate) {
            if_available(self.ResetState());
         }

         if constexpr (CT::TypeErased<C>) {
            //                                                          
            // This container is type-erased                            
            if constexpr (STRAT != AllocationStrategy::DontAllocate) {
               static_assert(not Shared,
                  "Can't EmplaceConstruct one dimension at a time in a "
                  "type-erased container. All types need to be set "
                  "prior to allocating for this to work. You have to "
                  "manually call SetType and AllocateFresh prior to "
                  "calling this function with STRAT == DontAllocate"
               );
            }

            if constexpr (sizeof...(A) == 1) {
               using A1 = typename Types<A...>::First;
               
               if constexpr (Same<A1, Describe>) {
                  // Describe-construct first element                   
                  if constexpr (CT::NotVoid<E>) {
                     // The type we're describing is statically known   
                     static_assert(CT::Dense<E>,
                        "Describe-construction works only for dense data");
                     static_assert(CT::DescribeConstructible<E>,
                        "Contained type is not describe-constructible");

                     if constexpr (STRAT != AllocationStrategy::DontAllocate)
                        self.template SetType<E, SID>();
                     LglsAssumeDev((self.template IsSame<E, SID>()), "Type mismatch");

                     // Allocate if we have to                          
                     if constexpr (STRAT == AllocationStrategy::FreshAllocate)
                        self.template AllocateFresh<SID>(1);
                     else if constexpr (STRAT == AllocationStrategy::Reallocate)
                        self.template AllocateMore<SID>(1);

                     new (self.template GetRaw<SID>()) E {LglsFwd(arguments)...};
                  }
                  else {
                     // The type we're describing isn't known statically
                     auto T = self.template GetTypeInner<SID>();
                     LglsAssert((bool) T,
                        "Unknown type for describe-construction");
                     LglsAssert(T.IsDense(),
                        "Describe-construction works only for dense data");
                     auto constructor = T.GetDescribeConstructor();
                     LglsAssert(constructor,
                        "Contained type is not describe-constructible");

                     // Allocate if we have to. Do it only after we're  
                     // sure that construction is possible              
                     if constexpr (STRAT == AllocationStrategy::FreshAllocate)
                        self.template AllocateFresh<SID>(1);
                     else if constexpr (STRAT == AllocationStrategy::Reallocate)
                        self.template AllocateMore<SID>(1);

                     // Describe-construct the first element            
                     constructor(self.template GetRaw<SID>(), LglsFwd(arguments)...);
                  }
               }
               else {
                  if constexpr (STRAT != AllocationStrategy::DontAllocate) {
                     if constexpr (CT::Handle<A1>)
                        self.AbsorbType(Copy(arguments)...);
                     else
                        self.DeduceType(arguments...);
                  }

                  // Allocate if we have to                             
                  if constexpr (STRAT == AllocationStrategy::FreshAllocate)
                     self.template AllocateFresh<SID>(1);
                  else if constexpr (STRAT == AllocationStrategy::Reallocate)
                     self.template AllocateMore<SID>(1);

                  // Construct the first element                        
                  if constexpr (CT::Copied<IntentOf(arguments)...>)
                     ThisCom::template EmplaceWithIntent<SID>(Refer(LglsFwd(arguments))...);
                  else
                     ThisCom::template EmplaceWithIntent<SID>(FWDIntent(arguments)...);
               }
            }
            else {
               static_assert(CT::NotVoid<E>,
                  "Too many arguments for emplacing in a type-erased container. "
                  "You should provide an 'E' type.");
               static_assert(CT::Dense<E>,
                  "Too many arguments for emplacing a sparse instance");

               // Set type if we have to                                
               if constexpr (STRAT != AllocationStrategy::DontAllocate)
                  self.template SetType<E, SID>();
               LglsAssumeDev((self.template IsSame<E, SID>()), "Type mismatch");

               // Construct the first element                           
               ThisCom::template EmplaceWithIntent<SID>(Abandon{E {LglsFwd(arguments)...}});
            }
         }
         else {
            //                                                          
            // This container is statically-typed. E is ignored.        
            // Allocate if we have to                                   
            if constexpr (STRAT == AllocationStrategy::FreshAllocate) {
               if_available(self.template AllocateFresh<SID>(1));
            }
            else if constexpr (STRAT == AllocationStrategy::Reallocate) {
               if_available(self.template AllocateMore<SID>(1));
            }

            // Construct the first element                              
            using T = TypeOf<C, SID>;

            if constexpr (sizeof...(A) != 1) {
               static_assert(CT::Dense<T>,
                  "Too many arguments for emplacing a sparse instance. "
                  "Use " + LastCppNameOf<C>() + "::New method instead of Emplace?"
               );

               ThisCom::Instantiate<T>(LglsFwd(arguments)...);
               /*if constexpr (requires { Decvq<T> {LglsFwd(arguments)...}; } )
                  ThisCom::template EmplaceWithIntent<SID>(Abandon {Decvq<T> {LglsFwd(arguments)...}});
               else
                  ThisCom::template EmplaceWithIntent<SID>(Abandon {Decvq<T> {LglsFwd(arguments.what)...}});*/
            }
            else {
               using A1 = Deint<decltype(arguments...[0])>;

               if constexpr (Same<T, A1> or CT::Handle<A1>) {
                  if constexpr (CT::Copied<IntentOf(arguments)...>)
                     ThisCom::template EmplaceWithIntent<SID>(Refer(LglsFwd(arguments))...);
                  else
                     ThisCom::template EmplaceWithIntent<SID>(FWDIntent(arguments)...);
               }
               else if constexpr (CT::Sparse<A1, T> and CT::DerivedFrom<Deptr<A1>, Deptr<T>>) {
                  if constexpr (CT::Copied<IntentOf(arguments)...>)
                     ThisCom::template EmplaceWithIntent<SID>(Refer(static_cast<T>(arguments))...);
                  else
                     ThisCom::template EmplaceWithIntent<SID>(NestIntentOf(arguments, static_cast<T>(arguments))...);
               }
               else ThisCom::Instantiate<T>(LglsFwd(arguments)...);
            }
         }
         
         // Update count always _after_ emplacement - EmplaceWithIntent 
         // might throw, and we wouldn't want to have valid elements if 
         // this happens!                                               
         if constexpr (STRAT == AllocationStrategy::FreshAllocate) {
            if_available(self.SetCountInner(1));
         }
         else if constexpr (STRAT == AllocationStrategy::Reallocate
         and requires { self.SetCountInner(1); }) {
            if (self.IsEmpty())
               self.SetCountInner(1);
         }

         // Update hash                                                 
         if_available(self.template SetHashInner<SID>(0));
      }
   };

   #undef ThisCom
}
