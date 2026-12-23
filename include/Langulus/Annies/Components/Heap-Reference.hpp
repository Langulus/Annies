///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "../Container.hpp"
#include <Langulus/CT/Downcastable.hpp>
#include <Langulus/CT/MinAlloc.hpp>
#include <Langulus/Utils/Pot.hpp>
#include <Langulus/Utils/Align.hpp>
#include <Langulus/Allocator.hpp>


namespace Langulus::Annies::Component
{
   ///                                                                        
   /// Adds a variable to a container that only references a remote heap.     
   /// No allocation interface is provided.                                   
   /// Increases the container's bytesize.                                    
   ///   @tparam ENTRY0 first heap provider                                   
   ///   @tparam ENTRYN optional extensions that include more data into       
   ///      the heap allocation. Each ID must correspond to a matching type   
   ///      component ID. Each entry also allows for pointer customization,   
   ///      including support for packed pointers. Also helps with debugging. 
   ///   @attention only the first ENTRY0::T type is used as a heap reference 
   ///      variable on the stack.                                            
   template<CT::HeapEntry ENTRY0, CT::HeapEntry...ENTRYN>
   struct HeapReference {
      /// Refers back to this particular component instance through the       
      /// deduced 'this'. Just for convenience. It is #undef-ed at the end of 
      /// this file.                                                          
      #define ThisCom self.HeapReference<ENTRY0, ENTRYN...>

      using CTTI_Component = Yup;
      using CTTI_ReflectAs = void;
      using Id             = Values<ENTRY0::Id, ENTRYN::Id...>;
      using HeapProvider   = Id;
      using StackRequest   = typename ENTRY0::T;

      static constexpr bool Shared = sizeof...(ENTRYN) > 0;
      static constexpr int  ComponentPrecedence = -2000;
      static constexpr bool HeapCanBeNull = true;
      static constexpr bool Reallocatable = false;

   protected:
      LglsComIterationOperators(friend);
      LglsComRemoval(friend);
      LglsComIndexedCommon(friend);
      LglsComIndexedCommonHashed(friend);
      LglsComIndexedLinear(friend);
      LglsComHeapMovable(friend);
      LglsComEmplacement(friend);
      LglsComComparison(friend);
      LglsComConversion(friend);
      LglsComCountStatic(friend);
      LglsComOwnershipEmergent(friend);
      LglsComOwnershipDeepEmergent(friend);
      LglsComHashEmergent(friend);
      LglsComMultiprovider(friend);

      template<CT::Container C>
      using Deep = typename Deref<C>::DeepType;

      template<CT::Container C>
      using Count = typename Deref<C>::CountType;

      template<CT::Container C>
      static constexpr auto CountMax = ::std::numeric_limits<Count<C>>::max();

   public:
      /// Dereference the first element inside the container                  
      template<CT::IndexedLinearly C>
      constexpr decltype(auto) operator * (this C&& self)
      requires (not ::std::is_void_v<Deptr<StackRequest>>) {
         LglsAssert(not self.IsEmpty(), "Container is empty");
         return *ThisCom::GetRaw();
      }

      /// Access the first element inside the container                       
      template<CT::IndexedLinearly C>
      constexpr auto* operator -> (this C&& self)
      requires (not ::std::is_void_v<DeptrAll<StackRequest>>) {
         LglsAssert(not self.IsEmpty(), "Container is empty");
         ForEachIndirection(ThisCom::GetRaw(), [](auto& i) {
            LglsAssert(i != nullptr, "Dereferencing nullptr");
         });
         return &DenseCast(ThisCom::GetRaw());
      }
      
      /// Get a direct access to the heap memory                              
      ///   @return null for every dimension if the first heap is null        
      ///   @attention using raw pointer while self.IsEmpty() may lead to     
      ///      undefined behavior                                             
      template<Cid SID = Id::First, CT::Container C>
      constexpr auto GetRaw(this C&& self) noexcept {
         using Tcvq = LglsMutIf(C, TypeOf<C, SID>*);
         if constexpr (SID == Id::First)
            return static_cast<Tcvq>(ThisCom::GetHeapInner());
         else {
            // Each subsequent dimension is located at:                 
            // prev_heap + prev_reserved * sizeof(prev_type)            
            //           + prev_footer                                  
            //           + alignment for next_type                      
            const auto heap     = ThisCom::template GetRawAs<uint8_t, SID - 1>();
            if (not heap)
               return static_cast<Tcvq>(nullptr);
            const auto reserved = self.GetReserved();
            const auto size     = self.template GetStride<SID - 1>();
            const auto indirect = self.template GetIndirections<SID - 1>();
            const auto footer   = Deref<C>::template DefineHeapFooter<SID - 1>(reserved, indirect);
            const auto align    = self.template GetAlignment<SID>();
            return reinterpret_cast<Tcvq>(
               Align(heap + reserved * size + footer, align)
            );
         }
      }

      /// Get a direct access to the heap memory                              
      ///   @attention using raw pointer while self.IsEmpty() may lead to     
      ///      undefined behavior                                             
      template<Cid SID = Id::First, CT::Container C>
      constexpr void* GetRawVoid(this C&& self) noexcept {
         return const_cast<void*>(static_cast<const void*>(ThisCom::template GetRaw<SID>()));
      }

      /// Get a direct access to the heap memory as a different type          
      ///   @attention using raw pointer while self.IsEmpty() may lead to     
      ///      undefined behavior                                             
      template<class T, Cid SID = Id::First, CT::Container C>
      constexpr auto GetRawAs(this C&& self) noexcept {
         using Tcvq = LglsMutIf(C, T*);
         return static_cast<Tcvq>(ThisCom::template GetRawVoid<SID>());
      }

      /// Get a direct access to the initialized heap memory's end.           
      ///   @attention this makes sense only when heap is contiguous.         
      template<Cid SID = Id::First, class C>
      constexpr auto GetRawEnd(this C&& self) noexcept {
         if constexpr (not CT::Contiguous<C>) {
            // Likely a table/map/set                                   
            return self.GetRawReserveEnd();
         }
         else if constexpr (CT::TypeErased<C>) {
            return ThisCom::template GetRawAs<uint8_t, SID>()
                     + self.template GetBytesize<SID>();
         }
         else {
            return ThisCom::template GetRaw<SID>() + self.GetCount();
         }
      }
    
      /// Get a direct access to the entire heap reserve's end.               
      template<Cid SID = Id::First, CT::Container C>
      constexpr auto GetRawReserveEnd(this C&& self) noexcept {
         const auto reserved = self.GetReserved();
         if constexpr (CT::TypeErased<C>) {
            return ThisCom::template GetRawAs<uint8_t, SID>()
                 + reserved * self.template GetStride<SID>();
         }
         else return ThisCom::template GetRaw<SID>() + reserved;
      }
      
      template<CT::NotVoid AS>
      decltype(auto) KeyAs(this auto&& self) requires Shared {
         return self.template As<AS, 0>();
      }
      template<CT::NotVoid AS>
      decltype(auto) ValAs(this auto&& self) requires Shared {
         return self.template As<AS, 1>();
      }

      /// A safe way to get the first sparse entry after being resolved to    
      /// the most concrete type. Available only if container has DeepType.   
      ///   @return the most concrete representation of the first item        
      ///   @note defined in Handle.hpp because it requires HandleDisowned    
      template<Cid SID = Id::First, CT::Contiguous C>
      auto GetResolved(this C&& self) -> RTTI::Block {
         if (self.IsEmpty())
            return {};

         RTTI::Block h {
            self.template GetRawVoid<SID>(),
            self.template GetType<SID>(),
            1
         };

         if constexpr (CT::TypeErased<C>)
            return h.GetResolved();
         else {
            using T = TypeOf<C, SID>;
            if constexpr (CT::Dense<T>)
               return h;
            else {
               auto& dense_item = DenseCast(self.template Get<T, SID>());
               if constexpr (CT::Downcastable<Decay<T>>)
                  return dense_item.Downcast();
               else
                  return {&dense_item, MetaDataOf<Decay<T>>(), 1};
            }
         }
      }

      /// Get first element, removing 'count' indirections                    
      ///   @attention throws if type is incomplete and origin was reached    
      ///   @tparam SID can be used to access specific dimension              
      ///   @param count how many levels of indirection to remove?            
      ///   @return the dense first element for chosen dimension              
      ///   @note defined in Handle.hpp because it requires HandleDisowned    
      template<Cid SID = Id::First, CT::Contiguous C>// requires Relevant<SID>
      auto GetDense(this C&& self, size_t count = -1) -> RTTI::Block {
         if (self.IsEmpty())
            return {};

         RTTI::Block h {
            self.template GetRawVoid<SID>(),
            self.template GetType<SID>(),
            1
         };
         return h.GetDense(count); //TODO lacks statically-typed routine
      }

      /// Get a handle from a pointer to an element                           
      template<CT::Container C>
      auto GetHandleFromPointer(this C&& self, CT::Sparse auto ptr) -> DecideHandle<C> {
         void const* unpacked_ptr = static_cast<void const*>(ptr);
         const auto memory_start = ThisCom::GetRawVoid();
         if (unpacked_ptr < memory_start)
            return {};

         const auto memory_end = ThisCom::GetRawReserveEnd();
         if (unpacked_ptr >= memory_end)
            return {};

         size_t offset;
         offset = reinterpret_cast<uint8_t const*>(unpacked_ptr)
                  - static_cast<uint8_t const*>(memory_start);
         offset /= self.GetStride();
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

         return true;
      }

   protected:
      /// Get the heap pointer (inner)                                        
      template<Cid SID = Id::First>
      constexpr auto& GetHeapInner(this auto&& self) noexcept {
         return self.template AccessStack<HeapReference>();
      }

      /// Set the heap pointer, any data pointer will do                      
      template<Cid SID = Id::First, CT::Sparse P>
      constexpr void SetHeapInner(this auto& self, P heap) assumptious {
         ThisCom::GetHeapInner() = static_cast<StackRequest>(
            const_cast<void*>(static_cast<void const*>(heap))
         );
      }

      /// Reset the heap pointer to null                                      
      template<Cid SID = Id::First>
      constexpr void SetHeapInner(this auto& self, nullptr_t) noexcept {
         ThisCom::GetHeapInner() = nullptr;
      }

      /// Default-initialization of this component                            
      void ConstructDefault(this auto& self) noexcept {
         ThisCom::SetHeapInner(nullptr);
      }
      
      /// Transfer from any kind of container.                                
      /// This is only a reference to a heap allocation and is not allowed    
      /// to allocate any new memory, so all this does is copy the heap       
      /// pointer, ignoring any intents.                                      
      ///   @param self deduced this                                          
      ///   @param intent the intent and container to transfer from           
      template<class C, CT::Intent I> requires CT::Container<I>
      void ConstructFrom(this C& self, I&& intent, size_t = 0) noexcept {
         ThisCom::SetHeapInner(intent->template GetRaw<Id::First>());
      }

      /// Transfer from any kind of container, respecting intents.            
      /// Do it for a particular dimension.                                   
      ///   @param intent The intent and container to transfer from.          
      template<Cid D, class C, CT::Intent I> requires CT::Container<I>
      void SliceFrom(this C& self, I&& intent) {
         static_assert(CT::Disowned<I>);
         ThisCom::SetHeapInner(intent->template GetRaw<D>());
      }

      /// Get a size based on reflected allocation page and count.            
      /// This will allocate memory for relevant headers, footers, and types  
      /// across all dimensions used in this heap component.                  
      ///   @param reserve the number of elements to request                  
      template<Cid SID = Id::First, CT::Container C>// requires Relevant<SID>
      auto RequestHeap(this C const& self, size_t reserve) assumptious -> Request {
         if constexpr (CT::ContainsOne<C>) {
            LglsAssumeDev(reserve == 1,
               "Container allows only one allocated element");
         }
         else if constexpr (C::InitialSize and C::GrowthFactor) {
            // We override allocation size with predefined parameters,  
            // if such are defined                                      
            size_t total = C::InitialSize;
            size_t growth = C::InitialSize;
            while (reserve > total) {
               growth *= C::GrowthFactor;
               total += growth;
            }
            reserve = total;
            //TODO when pagefile size is reached, start growing linearly by pagefile-sized intervals. this way we minimize cache misses in huge hash tables
         }

         Request result;
         const auto firstAlignment = size_t(self.template GetAlignment<Id::First>());
         result.mHeaderBytes = C::template DefineHeapHeader<Id::First>();
         if constexpr (Shared)
            result.mDataAlignment = firstAlignment;
         else
            result.mHeaderBytes = Align(result.mHeaderBytes, firstAlignment);
         size_t total = 0;

         if constexpr (C::template CountHeapFooterRequests<Id::First>()) {
            // When there are footer requests (heap requests that       
            // depend on count & indirections), we aren't allowed to    
            // change the requested reserve to avoid heap corruptions.  
            if constexpr (CT::TypeErased<C>) {
               // Check for reflected minimal allocation at runtime     
               const auto T = self.template GetType<Id::First>();
               LglsAssumeDev(T, "Requesting allocation size for an untyped container");
               total += reserve * T.GetSize();
               total += C::template DefineHeapFooter<Id::First>(reserve, T.GetIndirections());
            }
            else {
               // Check for reflected minimal allocation at compile-time
               using T = TypeOf<C, Id::First>;
               total += reserve * sizeof(T);
               total += C::template DefineHeapFooter<Id::First>(reserve, IndirectsOf<T>);
            }
         }
         else {
            // When there are no footer requests, we are allowed to     
            // reserve more bytes than requested. Makes reallocations   
            // less frequent and is thus faster.                        
            if constexpr (CT::TypeErased<C>) {
               // Check for reflected minimal allocation at runtime     
               const auto T = self.template GetType<Id::First>();
               LglsAssumeDev(T, "Requesting allocation size for an untyped container");
               const auto size = T.GetSize();
               size_t for_T = ::std::max(reserve * size, static_cast<size_t>(T.GetMinAllocation()));
               reserve = for_T / size;
               total += for_T;
            }
            else {
               // Check for reflected minimal allocation at compile-time
               using T = TypeOf<C, Id::First>;
               size_t for_T = ::std::max(reserve * sizeof(T), MinAllocOf<T>());
               reserve = for_T / sizeof(T);
               total += for_T;
            }
         }

         // Lay out dimensions relative to the aligned data start.      
         Values<ENTRYN::Id...>::ForEach([&]<Cid i>{
            size_t alignment, stride, indirects;
            if constexpr (CT::TypeErased<C>) {
               const auto T = self.template GetType<i>();
               LglsAssumeDev(T, "Requesting allocation size for an untyped container");
               alignment = size_t(T.GetAlignment());
               stride = T.GetSize();
               indirects = T.GetIndirections();
            }
            else {
               using T = TypeOf<C, i>;
               alignment = alignof(T);
               stride = sizeof(T);
               indirects = IndirectsOf<T>;
            }
            result.mDataAlignment = ::std::max(result.mDataAlignment, alignment);
            total = Align(total, alignment) + reserve * stride;
            total += C::template DefineHeapFooter<i>(reserve, indirects);
         });

         total += C::template DefineHeapFooterGlobal<Id::First>(reserve);
         if constexpr (Shared) {
            // The allocator aligns the block for the first dimension.  
            // Reserve enough padding for the worst possible block     
            // address when aligning the data past the header.         
            const auto blockAlignment = ::std::min(result.mDataAlignment,
               ::std::max(size_t(Alignment), firstAlignment));
            total += Align(result.mHeaderBytes, blockAlignment)
                  + result.mDataAlignment - blockAlignment;
         }
         else total += result.mHeaderBytes;

         result.mTotalBytes = Roof2(total);
         result.mReserved = reserve;
         return result;
      }
   };

   #undef ThisCom
}
