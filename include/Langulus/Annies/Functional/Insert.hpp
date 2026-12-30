///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include <Langulus/Annies/Components/Insertion.hpp>

#define TEMPLATE template<bool CONVERT, Cid ID, Cid...SHARED>
#define LGLSCOM  Insertion<CONVERT, ID, SHARED...>
#define ThisCom  self.Insertion<CONVERT, ID, SHARED...>


namespace Langulus::Annies::Component
{
   /// MARK: MakeGap                                                       
   /// Helper for moving stuff around to make space for more stuff         
   TEMPLATE template<CT::Handle H>
   void LGLSCOM::MakeGap(H const& start, size_t offset, size_t lhs_count, size_t rhs_count) {
      if (offset >= lhs_count)
         return;
   
      // We're moving to the right, so make sure we do it in         
      // reverse to avoid any potential overlap                      
      //TODO batch optimization for PODs
      size_t const moved = lhs_count - offset;
      auto src = start + (moved - 1);
      auto dst = src + rhs_count;
      auto const end = src - moved;
      while (src != end) {
         Id::ForEach([&]<Cid D>{
            dst.template EmplaceWithIntent<D>(Abandon {src});
         });
         --src; --dst;
      }
   }

   /// MARK: CopyRegion                                                    
   /// Helper for copying data from another place                          
   TEMPLATE template<CT::Handle H1, CT::Handle H2>
   void LGLSCOM::CopyRegion(H1& src, H2& dst, size_t count) {
      //TODO batch optimization for PODs
      auto const end = DeintCast(src) + count;
      while (src != end) {
         Id::ForEach([&]<Cid D>{
            dst.template EmplaceWithIntent<D>(Refer(src));
         });
         ++dst; ++src;
      }
   }
   
   /// MARK: CopyContainer                                                 
   /// Helper for copying data from another place                          
   TEMPLATE template<CT::Container C1, CT::Handle H2>
   void LGLSCOM::CopyContainer(C1&& src_container, H2& dst) {
      //TODO batch optimization for PODs
      using I = IntentOf(src_container);
      auto src = DeintCast(src_container).GetHandle();
      auto const end = DeintCast(src_container).GetRawEnd();
      while (src.GetRaw() != end) {
         Id::ForEach([&]<Cid D>{
            if constexpr (CT::Copied<I>)
               dst.template EmplaceWithIntent<D>(Refer(src));
            else
               dst.template EmplaceWithIntent<D>(I::Nest(src));
         });
         ++dst; ++src;
      }
   }

   /// MARK: Resize                                                        
   /// Reallocate and resize the container, either trimming excess elements
   /// or filling new ones with default-constructed values.                
   ///   @param desired_count number of elements to allocate and initialize
   ///   @return a reference to this container                             
   TEMPLATE template<CT::IndexedLinearly C> requires (not CT::Multidimensional<C>)
   C& LGLSCOM::Resize(this C& self, size_t desired_count) {
      self.Reserve(desired_count);
      self.FillDefault();
      return self;
   }

   /// MARK: Resize                                                        
   /// Reallocate and resize the container, either trimming excess elements
   /// or filling new ones with shallow copy-constructed values.           
   ///   @param desired_count number of elements to allocate and initialize
   ///   @param value the value to use for filling                         
   ///   @return a reference to this container                             
   TEMPLATE template<CT::IndexedLinearly C, CT::NoIntent V> requires (not CT::Multidimensional<C>)
   C& LGLSCOM::Resize(this C& self, size_t desired_count, V const& value) {
      self.Reserve(desired_count);
      self.Fill(value);
      return self;
   }

   /// MARK: Fill                                                          
   /// Fill all yet uninitialized elements with shallow copies of a given  
   /// value.                                                              
   ///   @param value value to shallow copy                                
   ///   @return a reference to this container                             
   TEMPLATE template<CT::IndexedLinearly C, CT::NoIntent V> requires (not CT::Multidimensional<C>)
   C& LGLSCOM::Fill(this C& self, V const& value) {
      const size_t count = self.GetCount();
      const size_t resrv = self.GetReserved();
      if (count == resrv)
         return self;

      auto h = self.GetHandle() + count;
      const auto end = h + (resrv - count);
      while (h != end) {
         h.EmplaceWithIntent(Refer(value));
         ++h;
      }

      self.GetCountInner() = resrv;
      if_available(self.SetHashInner(0));
      return self;
   }

   /// MARK: FillDefault                                                   
   /// Fill yet uninitialized elements with default constructed elements.  
   /// Nullable elements will be batch-zeroed.                             
   ///   @return a reference to this container                             
   TEMPLATE template<CT::IndexedLinearly C> requires (not CT::Multidimensional<C>)
   C& LGLSCOM::FillDefault(this C& self) {
      const size_t count = self.GetCount();
      const size_t resrv = self.GetReserved();
      if (count == resrv)
         return self;

      auto h = self.GetHandle() + count;
      const auto end = h + (resrv - count);
      while (h != end) {
         h.template EmplaceDefault<0, AllocationStrategy::DontAllocate>();
         ++h;
      }

      self.GetCountInner() = resrv;
      if_available(self.SetHashInner(0));
      return self;
   }

   /// MARK: InsertAt                                                      
   /// Insert one or more elements at the specified position. Supports     
   /// intents and arrays.                                                 
   /// Insertion, unlike concatenation, may attempt to convert arguments   
   /// (if AS is specified), or deepen the container, in order to be able  
   /// to insert.                                                          
   ///   @tparam FORCE if true, the container is allowed to deepen in      
   ///      order to incorporate elements of different types. Otherwise    
   ///      a compile-time or runtime exception will be thrown, if an      
   ///      incompatible type is encountered.                              
   ///   @attention If FORCE is enabled, and the index is somewhere in     
   ///      the middle of the container, it will be split in more than 2   
   ///      deep containers, so that insertion order is preserved.         
   ///   @param idx the index to insert at                                 
   ///   @param a1, an elements or arrays (and their intents) to insert    
   ///   @return the number of inserted elements (after any conversions)   
   TEMPLATE template<bool FORCE, class A1, class...AN, CT::IndexedLinearly C>
   auto LGLSCOM::InsertAt(this C& self, CT::Index auto&& idx, A1&& a1, AN&&...an) -> size_t {
      static_assert(CT::ContainsMany<C>,
         "Container should support multiple elements");

      if constexpr (CONVERT
      and not Same<TypeOf<C>, CT::RemoveAllBoundedArrays<A1>, CT::RemoveAllBoundedArrays<AN>...>) {
         // Conversion to AS required.                               
         size_t const initial_count = self.GetCountInner();
         size_t offset = self.SimplifyIndex(idx);
         // ConvertInsertInner uses ConcatAt, so any exceptions will 
         // be handled there                                         
         ThisCom::ConvertInsertInner(offset, LglsFwd(a1));
        (ThisCom::ConvertInsertInner(offset, LglsFwd(an)), ...);
         if_available(self.SetHashInner(0));
         return self.GetCountInner() - initial_count;
      }
      else {
         // No conversion required.                                  
         // Check all types, and gather the number of insertions.    
         bool deepened = false;
         size_t rhs_count = 0;

         if constexpr (sizeof...(an) == 0) {
            // Insertions have a common type                         
            if constexpr (not Same<A1, Describe>) {
               try {
                  if constexpr (CT::Handle<A1>)
                     self.AbsorbType(Copy(a1));
                  else
                     self.DeduceType(LglsFwd(a1));
               }
               catch (...) {
                  // Arguments of different types require deepening     
                  if constexpr (CT::TypeErased<C>)
                     return ThisCom::InsertByDeepeningInner(LglsFwd(a1), LglsFwd(an)...); //TODO insert at specific place
               }
            }

            ThisCom::PrepareForInsertion(LglsFwd(a1), rhs_count, deepened);
         }
         else if constexpr (Same<CT::ReflectedAs<CT::RemoveAllBoundedArrays<A1>>, CT::ReflectedAs<CT::RemoveAllBoundedArrays<AN>>...>) {
            // Insertions have a common type                         
            if constexpr (not Same<A1, Describe>)
               self.template SetType<Decvq<CT::ReflectedAs<CT::RemoveAllBoundedArrays<A1>>>>();

            ThisCom::PrepareForInsertion(LglsFwd(a1), rhs_count, deepened);
           (ThisCom::PrepareForInsertion(LglsFwd(an), rhs_count, deepened), ...);
         }
         else if constexpr (requires { typename ::std::common_type_t<CT::ReflectedAs<CT::RemoveAllBoundedArrays<A1>>, CT::ReflectedAs<CT::RemoveAllBoundedArrays<AN>>...>::type; }) {
            // Insertions have a common type                         
            if constexpr (not Same<A1, Describe>)
               self.template SetType<typename ::std::common_type_t<CT::ReflectedAs<CT::RemoveAllBoundedArrays<A1>>, CT::ReflectedAs<CT::RemoveAllBoundedArrays<AN>>...>::type>();

            ThisCom::PrepareForInsertion(LglsFwd(a1), rhs_count, deepened);
           (ThisCom::PrepareForInsertion(LglsFwd(an), rhs_count, deepened), ...);
         }
         else {
            // Arguments of different types require deepening        
            return ThisCom::InsertByDeepeningInner(LglsFwd(a1), LglsFwd(an)...); //TODO insert at specific place
         }
         
         size_t const lhs_count = self.GetCount();
         if (lhs_count == 0) {
            self.AssertZeroIndex(idx);

            if (not self.IsDisowned() and self.GetUses() == 1 and not deepened) {
               // This is empty, but preallocated                    
               if (rhs_count > self.GetReserved())
                  self.AllocateMore(rhs_count);
            }
            else {
               // This is empty and unallocated                      
               self.AllocateFresh(rhs_count);
            }
         
            auto to = self.GetHandle();
            try {
               InsertInner(to, LglsFwd(a1));
              (InsertInner(to, LglsFwd(an)), ...);
            }
            catch (...) {
               // Account for throws inside constructors
               size_t const inserted = to - self.GetHandle();
               TODO(); //TODO a gap remains, move things back
               self.SetCountInner(inserted);

               if constexpr (CT::NullTerminated<C>)
                  memset(to.GetRaw(), 0, 1);
               throw;
            }

            self.SetCountInner(rhs_count);
            if constexpr (CT::NullTerminated<C>)
               memset(to.GetRaw(), 0, 1);
            if_available(self.SetHashInner(0));
            return rhs_count;  
         }

         // Reallocate/branch out                                    
         size_t const all_count = lhs_count + rhs_count;
         size_t const offset    = self.SimplifyIndex(idx);

         self.BranchOut(all_count);
         auto to = self.GetHandle() + offset;
         MakeGap(to, offset, lhs_count, rhs_count);

         try {
            InsertInner(to, LglsFwd(a1));
           (InsertInner(to, LglsFwd(an)), ...);
         }
         catch (...) {
            // Account for throws inside constructors
            size_t const inserted = to - self.GetHandle();
            TODO(); //TODO a gap remains, move things back
            self.SetCountInner(inserted);

            if constexpr (CT::NullTerminated<C>)
               memset(to.GetRaw(), 0, 1);
            throw;
         }

         self.SetCountInner(all_count);
         if constexpr (CT::NullTerminated<C>)
            memset((self.GetHandle() + all_count).GetRaw(), 0, 1);
         if_available(self.SetHashInner(0));
         return rhs_count;
      }
   }

   /// MARK: ComposeAt                                                     
   /// Structure-preserving insertion that uses the best approach in order 
   /// to keep current hierarchy and states, but also reuse memory.        
   ///   @attention any disowned data will remain disowned                 
   ///   @tparam CONCAT whether or not concatenation is allowed            
   ///   @tparam FORCE insert even if types mismatch by deepening          
   ///   @param index the index at which to insert (if needed)             
   ///   @param value the value to smart-push                              
   ///   @param state a state to apply after pushing is done               
   ///   @return the number of pushed items (zero if unsuccessful)         
   TEMPLATE template<bool CONCAT, bool FORCE, CT::IndexedLinearly C>
   auto LGLSCOM::ComposeAt(
      this C& self, CT::Index auto&& idx, auto&& value
   ) -> size_t {
      using I = IntentOf(value);
      using T = Deint<I>;
      auto& other = DeintCast(value);
      const bool stateCompliant = ThisCom::CheckState(other);

      if constexpr (CT::DeepDense<T> and not CT::Handle<T>) {
         // We're inserting a deep item, so we can do various smart  
         // things before inserting, like absorbing and concatenating
         if (not other.IsValid())
            return 0;

         if (stateCompliant) {
            if (self.IsEmpty()) {
               // We can directly absorb                             
               self.AssignAbsorb(LglsFwd(value));
               return 1;
            }
   
            if constexpr (CONCAT) {
               // We are allowed to attempt concatenatenation        
               if (ThisCom::ConcatAt(LglsFwd(idx), LglsFwd(value)))
                  return 1;
            }
         }
      }

      // If reached, then none of the above succeeded - just push.   
      // If FORCE is enabled, this will deepen in order to preserve  
      // state, in the case there's conflict.                        
      return ThisCom::template ComposeInner<FORCE>(
         stateCompliant, LglsFwd(idx), LglsFwd(value)
      );
   }

   /// MARK: Insert                                                        
   /// Insert one or more elements at the performance-optimal position.    
   /// This usually means at the back of a contiguous container. Supports  
   /// intents and arrays.                                                 
   /// Insertion, unlike concatenation, may attempt to convert arguments   
   /// (if AS is specified), or deepen the container, in order to be able  
   /// to insert.                                                          
   ///   @tparam FORCE if true, the container is allowed to deepen in      
   ///      order to incorporate elements of different types. Otherwise    
   ///      a compile-time or runtime exception will be thrown, if an      
   ///      incompatible type is encountered.                              
   ///   @param a1, an elements (and their intents) to insert              
   ///   @return the number of inserted elements (after any conversions)   
   TEMPLATE template<bool FORCE, class A1, class...AN, class C>
   auto LGLSCOM::Insert(this C& self, A1&& a1, AN&&...an) -> size_t {
      static_assert(CT::ContainsMany<C>,
         "Container should support multiple elements");

      if constexpr (CONVERT and not Same<TypeOf<C>, CT::RemoveAllBoundedArrays<A1>, CT::RemoveAllBoundedArrays<AN>...>) {
         // Conversion to AS required.                               
         size_t const initial_count = self.GetCountInner();
         size_t offset = initial_count;
         // ConvertInsertInner uses ConcatAt, so any exceptions will 
         // be handled there                                         
         ThisCom::ConvertInsertInner(offset, LglsFwd(a1));
        (ThisCom::ConvertInsertInner(offset, LglsFwd(an)), ...);
         if_available(self.SetHashInner(0));
         return offset - initial_count;
      }
      else {
         // No conversion required.                                  
         // Gather the number of all elements and types.             
         // Empty containers can't change type. If one of the type   
         // changes raises a conflict, this function will throw.     
         bool deepened = false;
         size_t rhs_count = 0;

         if constexpr (sizeof...(an) == 0) {
            // Insertions have a common type                         
            if constexpr (not Same<A1, Describe>) {
               try {
                  if constexpr (CT::Handle<A1>)
                     self.AbsorbType(Copy(a1));
                  else
                     self.DeduceType(LglsFwd(a1));
               }
               catch (...) {
                  // Arguments of different types require deepening     
                  if constexpr (CT::TypeErased<C>)
                     return ThisCom::InsertByDeepeningInner(LglsFwd(a1), LglsFwd(an)...);
               }
            }
               
            ThisCom::PrepareForInsertion(LglsFwd(a1), rhs_count, deepened);
         }
         else if constexpr (Same<CT::ReflectedAs<CT::RemoveAllBoundedArrays<A1>>, CT::ReflectedAs<CT::RemoveAllBoundedArrays<AN>>...>) {
            // Insertions have a common type                         
            if constexpr (not Same<A1, Describe>)
               self.template SetType<Decvq<CT::ReflectedAs<CT::RemoveAllBoundedArrays<A1>>>>();

            ThisCom::PrepareForInsertion(LglsFwd(a1), rhs_count, deepened);
           (ThisCom::PrepareForInsertion(LglsFwd(an), rhs_count, deepened), ...);
         }
         else if constexpr (requires { typename ::std::common_type_t<CT::ReflectedAs<CT::RemoveAllBoundedArrays<A1>>, CT::ReflectedAs<CT::RemoveAllBoundedArrays<AN>>...>::type; }) {
            // Insertions have a common type                         
            if constexpr (not Same<A1, Describe>)
               self.template SetType<typename ::std::common_type_t<CT::ReflectedAs<CT::RemoveAllBoundedArrays<A1>>, CT::ReflectedAs<CT::RemoveAllBoundedArrays<AN>>...>::type>();

            ThisCom::PrepareForInsertion(LglsFwd(a1), rhs_count, deepened);
           (ThisCom::PrepareForInsertion(LglsFwd(an), rhs_count, deepened), ...);
         }
         else {
            // Arguments of different types require deepening        
            return ThisCom::InsertByDeepeningInner(LglsFwd(a1), LglsFwd(an)...);
         }

         // Reallocate/branch out                                    
         size_t const lhs_count = self.GetCount();
         size_t const all_count = lhs_count + rhs_count;
         self.BranchOut(all_count);
         
         // Insert the new                                           
         auto to = self.GetHandle() + lhs_count;
         try {
            InsertInner(to, LglsFwd(a1));
           (InsertInner(to, LglsFwd(an)), ...);
         }
         catch (...) {
            // Account for throws inside constructors                
            size_t const inserted = to - self.GetHandle();
            self.SetCountInner(inserted);
            if constexpr (CT::NullTerminated<C>)
               memset(to.GetRaw(), 0, 1);
            throw;
         }

         self.SetCountInner(all_count);
         if constexpr (CT::NullTerminated<C>)
            memset(to.GetRaw(), 0, 1);
         if_available(self.SetHashInner(0));
         return rhs_count;
      }
   }
   
   /// MARK: InsertDefault                                                 
   /// Insert a number of elements at the performance-optimal position.    
   /// This usually means at the back of a contiguous container. The       
   /// inserted elements will be default-constructed.                      
   ///   @param count the number of elements to insert                     
   TEMPLATE template<class C>
   auto LGLSCOM::InsertDefault(this C& self, size_t count) -> size_t {
      const auto previousCount = self.GetCount();
      self.AllocateMore(previousCount + count);

      if constexpr (not C::TypeErased) {
         using T = TypeOf<C>;
         if constexpr (CT::Nullable<T>) {
            // Zero the dense memory (optimization)                  
            memset(self.GetRaw() + previousCount, 0, count * sizeof(T));
         }
         else if constexpr (CT::Defaultable<T>) {
            // Construct requested elements one by one               
            auto to = self.GetRaw() + previousCount;
            const auto toEnd = to + count;
            try {
               while (to != toEnd) {
                  new (to) T {};
                  ++to;
               }
            } catch (...) {
               // Partial success                                    
               const auto constructed = to - self.GetRaw();
               self.SetCountInner(previousCount + constructed);
               throw;
            }
         }
         else static_assert(false,
            "Trying to default-construct elements that are "
            "incapable of default-construction/nullification"
         );
      }
      else {
         const auto T = self.GetType();
         if (T.IsNullable()) {
            // Zero the dense memory (optimization)                  
            const auto stride = T.GetSize();
            memset(
               self.template GetRawAs<uint8_t>() + previousCount * stride,
               0, count * stride
            );
         }
         else {
            const auto defaultConstructor = T.GetDefaultConstructor();
            LglsAssert(defaultConstructor,
               "Can't default-construct elements"
               " - no default constructor/nullification reflected"
            );

            // Construct requested elements one by one               
            const auto stride = T.GetSize();
            auto to = self.template GetRawAs<uint8_t>() + previousCount * stride;
            const auto toEnd = to + count * stride;
            try {
               while (to != toEnd) {
                  defaultConstructor(to);
                  to += stride;
               }
            } catch (...) {
               // Partial success                                    
               const auto constructed = (to - self.template GetRawAs<uint8_t>()) / stride;
               self.SetCountInner(previousCount + constructed);
               throw;
            }
         }
      }

      // Complete success                                            
      self.SetCountInner(previousCount + count);
      if_available(self.SetHashInner(0));
      return count;
   }

   /// MARK: Compose                                                       
   /// Structure-preserving insertion that uses the best approach in order 
   /// to keep current hierarchy and states, but also reuse memory as much 
   /// as possible.                                                        
   ///   @attention any disowned data will remain disowned                 
   ///   @tparam CONCAT whether or not concatenation is allowed            
   ///   @tparam FORCE insert even if types mismatch by deepening          
   ///   @param value the value to insert                                  
   ///   @return the number of pushed items (zero if unsuccessful)         
   TEMPLATE template<bool CONCAT, bool FORCE, CT::IndexedLinearly C>
   auto LGLSCOM::Compose(this C& self, auto&& value) -> size_t {
      using I = IntentOf(value);
      using T = Deint<I>;
      decltype(auto) other = DeintCast(value);
      bool stateCompliant = true;

      if constexpr (CT::DeepDense<T> and not CT::Handle<T>) {
         // We're inserting a deep item, so we can do various smart  
         // things before inserting, like absorbing and concatenating
         if (not other.IsValid())
            return 0;

         stateCompliant = ThisCom::CheckState(other);
         if (stateCompliant) {
            if (self.IsEmpty()) {
               // We can directly absorb. Just make sure we preserve 
               // the state.                                         
               const auto state_backup = self.GetStateInner().mState;
               self.AssignAbsorb(LglsFwd(value));
               self.GetStateInner().mState |= state_backup;
               return 1;
            }
   
            if constexpr (CONCAT) {
               // We are allowed to attempt concatenatenation        
               try {
                  if (ThisCom::Concat(LglsFwd(value)))
                     return 1;
               }
               catch(...) {
                  // Most likely type mismatch, ignore it.           
               }
            }
         }
      }

      // If reached, then none of the above succeeded - just push.   
      // If FORCE is enabled, this will deepen in order to preserve  
      // state, in the case there's conflict.                        
      return ThisCom::template ComposeInner<FORCE>(
         stateCompliant, Index::Back, LglsFwd(value)
      );
   }
   
   /// MARK: ConcatAt                                                      
   /// Concatenation at specific index.                                    
   /// Unlike InsertAt, concatenation always inserts the contents of the   
   /// argument containers one by one, without conversion.                 
   /// Possible only for contiguous containers with multiple elements.     
   ///   @param idx the index to insert at                                 
   ///   @param a1_intent, an_intent the containers to insert at the given 
   ///      position                                                       
   ///   @return the number of concatenated elements                       
   TEMPLATE template<CT::IndexedLinearly C, CT::IndexedLinearly T>
   auto LGLSCOM::ConcatAt(this C& self, CT::Index auto&& idx, T&& data) -> size_t {
      static_assert(CT::ContainsMany<C>,
         "Container should support multiple elements");

      size_t const rhs_count = DeintCast(data).GetCount();
      if (not rhs_count)
         return 0;
      
      size_t const lhs_count = self.GetCount();
      if (lhs_count == 0) {
         self.AssertZeroIndex(idx);

         if (not self.IsDisowned() and self.GetUses() == 1) {
            // This is empty, but preallocated                       
            if (rhs_count > self.GetReserved())
               self.AllocateMore(rhs_count);
         }
         else {
            // This is empty and unallocated                         
            self.AllocateFresh(rhs_count);
         }
         
         auto dst = self.GetHandle();
         auto src = DeintCast(data).GetHandle();
         try {
            CopyRegion(src, dst, rhs_count);
         }
         catch (...) {
            // Account for throws inside constructors                
            size_t const inserted = dst - self.GetHandle();
            TODO(); //TODO a gap remains, move things back
            self.SetCountInner(inserted);

            if constexpr (CT::NullTerminated<C>)
               memset(dst.GetRaw(), 0, 1);
            throw;
         }

         self.SetCountInner(rhs_count);
         if constexpr (CT::NullTerminated<C>)
            memset(dst.GetRaw(), 0, 1);

         // Update hash                                                 
         if_available(self.SetHashInner(0));
         return rhs_count;  
      }

      // Reallocate/branch out                                       
      size_t const all_count = lhs_count + rhs_count;
      size_t const offset    = self.SimplifyIndex(idx);

      if (not self.IsDisowned() and self.GetUses() == 1) {
         // No need to branch-out                                    
         self.AllocateMore(all_count);
         auto dst = self.GetHandle() + offset;
         MakeGap(dst, offset, lhs_count, rhs_count);
         auto src = DeintCast(data).GetHandle();
         try {
            CopyRegion(src, dst, rhs_count);
         }
         catch (...) {
            // Account for throws inside constructors                
            size_t const inserted = dst - self.GetHandle();
            TODO(); //TODO a gap remains, move things back
            self.SetCountInner(inserted);
            if constexpr (CT::NullTerminated<C>)
               memset(dst.GetRaw(), 0, 1);
            throw;
         }
      }
      else {
         // We need to branch-out: insert old and new elements       
         // in another container, which we will later swap.          
         C temp {Disown{self}};
         temp.Reserve(all_count);
         auto src = self.GetHandle();
         auto dst = temp.GetHandle();

         // Copy original before 'offset'                            
         CopyRegion(src, dst, offset);

         // Copy new elements in the gap                             
         try {
            CopyRegion(src, dst, rhs_count);
         }
         catch (...) {
            // Account for throws inside constructors                
            size_t const inserted = dst - self.GetHandle();
            TODO(); //TODO a gap remains, move things back
            self.SetCountInner(inserted);
            if constexpr (CT::NullTerminated<C>)
               memset(dst.GetRaw(), 0, 1);
            throw;
         }

         // Copy original after 'offset'                             
         CopyRegion(src, dst, lhs_count - offset);

         // Swap                                                     
         self.Swap(temp);
      }

      self.SetCountInner(all_count);
      if constexpr (CT::NullTerminated<C>)
         memset((self.GetHandle() + all_count).GetRaw(), 0, 1);
      if_available(self.SetHashInner(0));
      return rhs_count;
   }

   /// MARK: Concat                                                        
   /// Concatenation at the back.                                          
   /// Unlike Insert, concatenation always inserts the contents of the     
   /// argument containers one by one, without conversion.                 
   /// Possible only for contiguous containers with multiple elements.     
   ///   @param a1_intent, an_intent the containers to concatenate to the  
   ///      right of 'this'                                                
   ///   @return the number of concatenated elements                       
   TEMPLATE template<CT::IndexedLinearly C, CT::Container A1, CT::Container...AN>
   auto LGLSCOM::Concat(this C& self, A1&& a1_intent, AN&&...an_intent) -> size_t {
      static_assert(CT::ContainsMany<C>,
         "Container should support multiple elements");

      // Gather the number of all elements and types.                
      // Empty containers can't change type. If one of the type      
      // changes raises a conflict, this function will throw.        
      size_t rhs_count = 0;
      ThisCom::PrepareForAbsorption(LglsFwd(a1_intent), rhs_count);
     (ThisCom::PrepareForAbsorption(LglsFwd(an_intent), rhs_count), ...);
      if (not rhs_count)
         return 0;
      
      // Reallocate/branch out                                       
      size_t const lhs_count = self.GetCount();
      size_t const all_count = lhs_count + rhs_count;
      self.BranchOut(all_count);
      
      // Concatenate all new containers                              
      auto to = self.GetHandle() + lhs_count;
      try {
         CopyContainer(LglsFwd(a1_intent), to);
        (CopyContainer(LglsFwd(an_intent), to), ...);
      }
      catch (...) {
         // Account for throws inside constructors                   
         size_t const inserted = to - self.GetHandle();
         self.SetCountInner(inserted);

         if constexpr (CT::NullTerminated<C>)
            memset(to.GetRaw(), 0, 1);
         throw;
      }

      self.SetCountInner(all_count);
      if constexpr (CT::NullTerminated<C>)
         memset(to.GetRaw(), 0, 1);
      if_available(self.SetHashInner(0));
      return rhs_count;
   }
      
   /// Gather items from source container, and fill this one               
   ///   @param source container to gather from, type acts as filter       
   ///   @return the number of gathered elements                           
   TEMPLATE template<CT::Container C, CT::Container SRC>
   size_t LGLSCOM::GatherFrom(this C& self, SRC&& source) {
      return ThisCom::template GatherInner<false>(FWDIntent(source));
   }

   /// Same as above, but in reverse                                       
   TEMPLATE template<CT::Container C, CT::Container SRC>
   size_t LGLSCOM::GatherFromReverse(this C& self, SRC&& source) {
      return ThisCom::template GatherInner<true>(FWDIntent(source));
   }

   /// Gather items of specific state from source container, and fill this 
   ///   @tparam D custom deep type to nest in. WIll use C::DeepType if    
   ///      not specified or void                                          
   ///   @param source container to gather from, type acts as filter       
   ///   @param state state filter                                         
   ///   @return the number of gathered elements                           
   TEMPLATE template<class D, CT::Container C, CT::Container SRC>
   size_t LGLSCOM::GatherFrom(this C& self, SRC&& source, auto&& condition) {
      using DEEP = Tif<::std::is_void_v<D>, typename C::DeepType, D>;
      return ThisCom::template GatherPolarInner<false, DEEP>(
         FWDIntent(source), LglsFwd(condition)
      );
   }

   /// Same as above, but in reverse                                       
   TEMPLATE template<class D, CT::Container C, CT::Container SRC>
   size_t LGLSCOM::GatherFromReverse(this C& self, SRC&& source, int state) {
      using DEEP = Tif<::std::is_void_v<D>, typename C::DeepType, D>;
      return ThisCom::template GatherPolarInner<true, DEEP>(
         FWDIntent(source), state
      );
   }

   /// MARK: Protected                                                     
   /// Gather items from source container, and fill this one.              
   /// Local type acts as a filter to what gets gathered.                  
   ///   @tparam REVERSE are we gathering in reverse?                      
   ///   @tparam D custom deep type to nest in. No nesting will happen if  
   ///      void                                                           
   ///   @param source source container and intent                         
   ///   @return the number of gathered elements                           
   TEMPLATE template<bool REVERSE, class D, CT::Container C, CT::Container SRC>
   requires CT::Intent<SRC>
   size_t LGLSCOM::GatherInner(this C& self, SRC&& source) {
      if constexpr (not ::std::is_void_v<D>) {
         static_assert(CT::Deep<D> and CT::Decayed<D>, "D is not deep");
         if (source->template Is<D>() and not self.IsDeep()) {
            // Gather from each subcontainer, regardless if sparse   
            // or not                                                
            size_t count = 0;
            source->Apply([&](auto& i) {//TODO reverse?
               count += ThisCom::template GatherInner<REVERSE, D>(
                  NestIntentOf(source, *static_cast<D*>(i.GetDense().data)/*template Get<D>()*/)
               );
            });
            return count;
         }
      }

      //TODO why all these checks? can't we just Concat and disregard any exceptions?
      if constexpr (not CT::TypeErased<C>) {
         // Output container is strictly typed, we can't make loose  
         // matches                                                  
         if (source->IsSame(self))
            return ThisCom::Concat(LglsFwd(source));
         else
            return 0;
      }
      else {
         if (self.IsTypeConstrained()) {
            // Output container is strictly typed, we can't make     
            // loose matches                                         
            if (source->IsSame(self))
               return ThisCom::Concat(LglsFwd(source));
            else
               return 0;
         }
         else {
            // Output is not strictly typed, so we can afford a      
            // looser comparison                                     
            return ThisCom::Concat(LglsFwd(source));
         }
      }
   }

   /// Gather items of specific phase from input container and fill output 
   ///   @tparam REVERSE are we gathering in reverse?                      
   ///   @tparam D custom deep type to nest in. No nesting will happen if  
   ///      void                                                           
   ///   @param source source container and intent                         
   ///   @param state the data state filter                                
   ///   @return the number of gathered elements                           
   TEMPLATE template<bool REVERSE, class D, CT::Container C, CT::Container SRC> requires CT::Intent<SRC>
   size_t LGLSCOM::GatherPolarInner(this C& self, SRC&& source, auto&& condition) {
      if (not condition(DeintCast(source))) {
         if constexpr (not ::std::is_void_v<D>) {
            static_assert(CT::Deep<D> and CT::Decayed<D>, "D is not deep");  
            if (not source->IsMissing() and source->template Is<D>()) {
               // States don't match, but we can dig deeper if Deep  
               // and Now, since Now state is permissive, regardless 
               // if sparse or not.                                  
               C localOutput;
               localOutput.SetType(self.GetType());
               localOutput.SetState(source->GetUnconstrainedState());
               source->Apply([&](auto& i) {//TODO reverse?
                  localOutput.template GatherPolarInner<REVERSE, D>(
                     NestIntentOf(source, *static_cast<D*>(i.GetDense().data)), 
                     condition
                  );
               });
               localOutput.ResetMissing();
               return ThisCom::Compose(Abandon(localOutput));
            }
         }

         // State mismatch                                           
         return 0;
      }

      //                                                             
      // If reached, then source is flat and neutral/same            
      if (not self.IsTyped()) {
         // Any output will do, so no need to iterate at all         
         return ThisCom::Compose(LglsFwd(source));
      }

      // Iterate subpacks if any                                     
      C localOutput;
      localOutput.SetType(self.GetType());
      localOutput.SetState(source->GetState());
      localOutput.template GatherInner<REVERSE, D>(LglsFwd(source));
      localOutput.ResetMissing();
      return ThisCom::Concat(Abandon(localOutput));
   }

   /// Helper function that gathers the number of elements and types.      
   /// An incompatible type will result in 'deepened' being true, and      
   /// 'out_count' being rewritten to reflect the number of required sub-  
   /// containers.                                                         
   ///   @attention operates in all relevant dimensions simultaneously     
   TEMPLATE template<class C, class A>
   void LGLSCOM::PrepareForInsertion(this C& /*self*/, A&& /*a*/, size_t& out_count, bool& /*deepened*/) {
      if constexpr (CT::Handle<A>) {
         // Inserting handles                                        
         /*if (not deepened) {
            try {
               self.AbsorbType(Copy(a));
            } catch(...) {
               deepened = true;
               out_count = 2;
               return;
            }
            ++out_count;
         }
         else*/ ++out_count;
      }
      else {
         // Inserting element or an array                            
         /*if (not deepened) {
            try {
               self.DeduceType(LglsFwd(a));
            } catch(...) {
               deepened = true;
               out_count = 2;
               return;
            }*/
            if constexpr (CT::BoundedArray<A>)
               out_count += sizeof(Deint<A>) / sizeof(CT::RemoveAllBoundedArrays<A>);
            else
               ++out_count;
         /*}
         else ++out_count;*/
      }
   }

   /// Helper function that gathers the number of elements and types.      
   /// Empty containers can't change this container's type. If one of the  
   /// type changes raises a conflict the function will throw.             
   ///   @attention operates in all relevant dimensions simultaneously     
   TEMPLATE template<CT::IndexedLinearly C, CT::Container A>
   void LGLSCOM::PrepareForAbsorption(this C& self, A&& a, size_t& out_count) {
      const auto c = DeintCast(a).GetCount();
      if (not c)
         return;

      self.AbsorbType(Copy(a));
      out_count += c;
   }

   /// MARK: ConvertInsertInner                                            
   TEMPLATE template<CT::IndexedLinearly C, class T>
   void LGLSCOM::ConvertInsertInner(this C& self, size_t& at, T&& a) {
      using I  = IntentOf(a);
      using IT = CT::RemoveAllBoundedArrays<I>;
      static_assert(CONVERT and not Same<TypeOf<C>, IT>,
         "Use InsertInner instead");

      // Convert all arguments and then concatenate the results      
      C converted;
      if constexpr (requires { self.GetDictionary(); }) {
         auto dictionary = self.GetDictionary();
         if (not dictionary) {
            self.Reserve(1);
            dictionary = self.GetDictionary();
         }

         if constexpr (CT::BoundedArray<T>) {
            for (size_t i = 0; i < ExtentOf<T>; ++i)
               Langulus::Serialize(DeintCast(a)[i], converted, dictionary);
         }
         else Langulus::Serialize(DeintCast(a), converted, dictionary);
      }
      else {
         if constexpr (CT::BoundedArray<T>) {
            for (size_t i = 0; i < ExtentOf<T>; ++i)
               Langulus::Serialize(DeintCast(a)[i], converted);
         }
         else Langulus::Serialize(DeintCast(a), converted);
      }

      size_t const offset = converted.GetCount();
      ThisCom::ConcatAt(at, Abandon {converted});
      at += offset;
   }

   /// MARK: InsertInner                                                   
   /// A deeply unsafe function, that places 'a' at handle 'to'            
   /// and moves handle further. Supports T being a bounded array.         
   /// Does not perform conversion.                                        
   ///   @attention works in all dimensions at once                        
   TEMPLATE template<CT::Handle H, class T>
   void LGLSCOM::InsertInner(H& to, T&& a) {
      using I  = IntentOf(a);
      
      if constexpr (CONVERT) {
         LglsAssumeDev(to.template IsSame<CT::RemoveAllBoundedArrays<T>>(),
            "Use ConvertInsertInner instead");
      }

      // Non-converting insertion                                    
      if constexpr (CT::BoundedArray<T>) {
         for (size_t i = 0; i < ExtentOf<T>; ++i) {
            if constexpr (Same<Deint<I>, Describe>)
               InsertInner(to, a[i]);
            else if constexpr (CT::Copied<I>)
               InsertInner(to, Refer(DeintCast(a)[i]));
            else
               InsertInner(to, I::Nest(DeintCast(a)[i]));
         }
      }
      else {
         Id::ForEach([&]<Cid D>{
            if constexpr (Same<Deint<I>, Describe>)
               to.template EmplaceWithIntent<D>(LglsFwd(a));
            else if constexpr (CT::Copied<I>)
               to.template EmplaceWithIntent<D>(Refer(LglsFwd(a)));
            else
               to.template EmplaceWithIntent<D>(FWDIntent(a));
         });

         ++to;
      }
   }

   /// MARK: InsertByDeepeningInner                                           
   TEMPLATE template<class A1, class...AN, CT::IndexedLinearly C>
   size_t LGLSCOM::InsertByDeepeningInner(this C& self, A1&& a1, AN&&...an) {
      if constexpr (requires { typename C::DeepType; }) {
         // Arguments of different types require deepening              
         static_assert(not Same<A1, Describe> and ((not Same<AN, Describe>) and ...),
            "Can't intermix different types with Describe intent. "
            "Insert them separately."
         );

         using DT = typename C::DeepType;
         // LOCAL (not upstream): `self` is rebuilt in place from a fresh
         // container below, which dropped members outside the components,
         // e.g. a Recipe's target ("nodata" after `recipe << otherType`).
         [[maybe_unused]] const auto keepTarget = [&] {
            if constexpr (requires { self.GetTarget(); }) return self.GetTarget();
            else return 0;
         }();
         C deepened;
         if (self.IsEmpty()) {
            if (self.IsValid())
               deepened.Insert(DT {Langulus::Absorb, Refer(self)});
            self.Reset();
         }
         else
            deepened.Insert(DT {Langulus::Absorb, Abandon {self}});
         deepened.Insert(DT {Langulus::Piecewise, LglsFwd(a1)});
        (deepened.Insert(DT {Langulus::Piecewise, LglsFwd(an)}), ...);

         new (&self) C {Langulus::Absorb, Abandon{deepened}};
         if constexpr (requires { self.SetTarget(keepTarget); })
            self.SetTarget(keepTarget);
         if_available(self.SetHashInner(0));
         return 1 + sizeof...(an);
      }
      else {
         LglsError("Can't deepen to incorporate differently typed arguments");
         return 0;
      }
   }

   /// MARK: CheckState                                                    
   /// Check state compatibility for composition. Rules are:               
   /// 1. An invalid container is compatible with any other                
   /// 2. If one or more of the containers is disowned, they are always    
   ///    incompatible.                                                    
   /// 3. In order to be compatible, a container has to be either capable  
   ///    of being deepened, or matching the other type exactly.           
   /// 4. Missing containers are not compatible with non-missing ones.     
   ///    If both containers are missing, they are compatible only if they 
   ///    both are either past or future at the same time.                 
   /// 5. Containers of different or-ness are only compatible if one of    
   ///    the containers has count <= 1. That's the one case when or-ness  
   ///    does not matter at all.                                          
   ///   @param other the block to check                                   
   ///   @return true if state is compatible                               
   TEMPLATE
   constexpr bool LGLSCOM::CheckState(this auto const& self, CT::Container auto const& other) noexcept {
      // 1.                                                          
      if (not self.IsValid() or not other.IsValid())
         return true;

      // 2.                                                          
      if constexpr (requires { self.IsDisowned(); }) {
         if (self.IsDisowned())
            return false;
      }

      if constexpr (requires { other.IsDisowned(); }) {
         if (other.IsDisowned())
            return false;
      }

      // 3.                                                          
      if constexpr (requires { self.IsTypeConstrained(); }) { //TODO IsTypeConstrained is allowed as long as it is deepenable?
         if (self.IsTypeConstrained() and not other.IsExact(self))
            return false;
      }

      // 4.                                                          
      if constexpr (requires { self.IsMissing(); } and requires { other.IsMissing(); }) {
         if (self.IsMissing() != other.IsMissing() or self.IsFuture() != other.IsFuture())
            return false;
      }
      else if constexpr (requires { self.IsMissing(); } and not requires { other.IsMissing(); }) {
         if (self.IsMissing())
            return false;
      }
      else if constexpr (not requires { self.IsMissing(); } and requires { other.IsMissing(); }) {
         if (other.IsMissing())
            return false;
      }

      // 5.                                                          
      if constexpr (requires { self.IsOr(); } and requires { other.IsOr(); }) {
         if (self.IsOr() != other.IsOr() and self.GetCount() > 1 and other.GetCount() > 1)
            return false;
      }
      else if constexpr (requires { self.IsOr(); } and not requires { other.IsOr(); }) {
         if (self.IsOr() and self.GetCount() > 1 and other.GetCount() > 1)
            return false;
      }
      else if constexpr (not requires { self.IsOr(); } and requires { other.IsOr(); }) {
         if (other.IsOr() and self.GetCount() > 1 and other.GetCount() > 1)
            return false;
      }
      
      return true;
   }

   /// Inner composition function                                          
   ///   @tparam FORCE insert even if types mismatch, by making this       
   ///      container deeper.                                              
   ///   @param stateCompliant whether states are compatible               
   ///   @param index the place to insert at                               
   ///   @param value the value to concatenate                             
   ///   @return the number of inserted elements                           
   TEMPLATE template<bool FORCE, CT::IndexedLinearly C>
   auto LGLSCOM::ComposeInner(
         this C& self, bool stateCompliant, CT::Index auto&& index, auto&& value
   ) -> size_t {
      using I = IntentOf(value);
      using T = Deint<I>;

      if constexpr (CT::TypeErased<C>) {
         const auto matchesType = [&] {
            if constexpr (CT::Handle<T>)
               return self.IsSame(DeintCast(value).GetType());
            else
               return self.template IsSame<T>();
         };
         const auto wrap = [&] {
            if constexpr (CT::Handle<T>)
               return Deep<C> {Piecewise, LglsFwd(value)};
            else
               return Deep<C> {LglsFwd(value)};
         };
         if ((not self.IsTyped() and not self.IsValid()) or matchesType()) {
            // Mutate-insert inside untyped container                
            return ThisCom::template InsertAt<false>(index, LglsFwd(value));
         }
         else if (self.IsEmpty() and self.IsTyped() and not self.IsTypeConstrained()) {
            // If incompatibly typed but empty and not constrained,  
            // we can still reset the container and reuse it         
            self.Reset();
            return ThisCom::template InsertAt<false>(index, LglsFwd(value));
         }
         else if (self.IsDeep()) {
            // Already deep, push value wrapped in a container       
            if (not stateCompliant) {
               // If container is not or-compliant after insertion,  
               // we need to add another layer                       
               self.Deepen();
            }

            return ThisCom::template InsertAt<false>(index, wrap());
         }

         if constexpr (FORCE) {
            // If this is reached, all else failed, but we are       
            // allowed to deepen, so just do it. State will be       
            // duplicated.                                           
            const auto state_backup = self.GetStateInner().mState;
            self.Deepen();
            self.GetStateInner().mState |= state_backup;
            return ThisCom::template InsertAt<false>(index, wrap());
         }
         else return 0;
      }
      else {
         if constexpr (Same<TypeOf<C>, T>) {
            // Insert to a same-typed container                      
            return ThisCom::template InsertAt<false>(
               index, LglsFwd(value)
            );
         }
         else if constexpr (CT::Deep<TypeOf<C>>) {
            // Already deep, push value wrapped in a container       
            if (not stateCompliant) {
               // If container is not or-compliant after insertion,  
               // we need to add another layer                       
               self.Deepen();
            }

            return ThisCom::template InsertAt<false>(
               index, Deep<C> {LglsFwd(value)} //TODO are we allowed to absorb here? should we use Piecewise?
            );
         }
         else return 0;
      }
   }
}

#undef TEMPLATE
#undef LGLSCOM
#undef ThisCom
