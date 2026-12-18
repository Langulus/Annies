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
#define LGLSCOM  Merging<CONVERT, ID, SHARED...>
#define ThisCom  self.Merging<CONVERT, ID, SHARED...>


namespace Langulus::Annies::Component
{
   /// MARK: MergeAt                                                          
   /// Insert one or more elements at the specified position only if the      
   /// elements don't exist elsewhere. Supports intents and arrays.           
   ///   @param idx the index to insert at                                    
   ///   @param a1, an elements or arrays (and their intents) to merge        
   ///   @return the number of inserted elements (after any conversions)      
   TEMPLATE template<class A1, class...AN, CT::IndexedLinearly C>
   auto LGLSCOM::MergeAt(this C& self, CT::Index auto&& idx, A1&& a1, AN&&...an) -> size_t {
      static_assert(CT::ContainsMany<C>,
         "Container should support multiple elements");

      size_t offset;
      if (self.IsEmpty()) {
         self.AssertZeroIndex(idx);
         offset = 0;
      }
      else offset = self.SimplifyIndex(idx);
      const size_t initial_count = self.GetCount();

      auto merge = [&](auto&& recurse, auto&& item) -> void {
         using I = IntentOf(item);
         if constexpr (CT::BoundedArray<decltype(item)>) {
            for (auto& element : DeintCast(item))
               recurse(recurse, I::Nest(element));
         }
         else if constexpr (CONVERT and CT::Handle<decltype(item)>) {
            auto&& handle = DeintCast(item);
            if constexpr (CT::TypeErased<decltype(item)>) {
               if (handle.template IsSame<TypeOf<C>>())
                  recurse(recurse, I::Nest(handle.template As<TypeOf<C>>()));
               else
                  ThisCom::ConvertMergeInner(offset, LglsFwd(item));
            }
            else
               recurse(recurse, I::Nest(*handle));
         }
         else if constexpr (CONVERT and not Same<TypeOf<C>, CT::RemoveAllBoundedArrays<decltype(item)>>) {
            ThisCom::ConvertMergeInner(offset, LglsFwd(item));
         }
         else {
            size_t counter = 0;
            ::std::vector<size_t> reduced;
            ThisCom::PrepareForMerging(FWDIntent(item), counter, reduced);
            if (not reduced.empty()) {
               self.InsertAt(offset, LglsFwd(item));
               ++offset;
            }
         }
      };

      merge(merge, LglsFwd(a1));
     (merge(merge, LglsFwd(an)), ...);
      return self.GetCount() - initial_count;
   }

   /// MARK: MergeRangeAt                                                     
   TEMPLATE template<CT::IndexedLinearly C>
   auto LGLSCOM::MergeRangeAt(this C& self, CT::Index auto idx, CT::Container auto&& other) -> Count<C> {
      size_t offset;
      if (self.IsEmpty()) {
         self.AssertZeroIndex(idx);
         offset = 0;
      }
      else offset = self.SimplifyIndex(idx);
      const size_t initial_count = self.GetCount();
      auto&& source = DeintCast(other);
      if constexpr (Same<C, Deint<decltype(other)>>) {
         if (&source == &self) {
            C snapshot {Refer(source)};
            return ThisCom::MergeRangeAt(offset, NestIntentOf(other, snapshot));
         }
      }
      auto apply = [&](auto& input) {
         input.Apply([&](auto& h) {
            offset += self.MergeAt(offset, NestIntentOf(other, h));
         });
      };
      if constexpr (CT::Cloned<decltype(other)>) {
         // Clone reads through the handle; retain its actual element type.
         apply(const_cast<Decay<decltype(source)>&>(source));
      }
      else
         apply(source);
      return self.GetCount() - initial_count;
   }

   /// MARK: Merge                                                            
   /// Insert one or more elements at the performance-optimal position only   
   /// if the elements don't exist elsewhere. This usually means at the       
   /// back of a contiguous container. Supports intents and arrays.           
   ///   @param a1, an elements (and their intents) to insert                 
   ///   @attention this is for linearly indexed containers only              
   ///   @return the number of inserted elements (after any conversions)      
   TEMPLATE template<class A1, class...AN, class C> requires (not CT::Multidimensional<C>)
   auto LGLSCOM::Merge(this C& self, A1&& a1, AN&&...an) -> size_t {
      static_assert(CT::ContainsMany<C>,
         "Container should support multiple elements");

      if constexpr (CONVERT and not Same<TypeOf<C>, CT::RemoveAllBoundedArrays<A1>, CT::RemoveAllBoundedArrays<AN>...>) {
         // Conversion to C required.                                   
         size_t const initial_count = self.GetCountInner();
         size_t offset = initial_count;
         // ConvertInsertInner uses ConcatAt, so any exceptions will    
         // be handled there                                            
         ThisCom::ConvertMergeInner(offset, LglsFwd(a1));
        (ThisCom::ConvertMergeInner(offset, LglsFwd(an)), ...);
         if_available(self.SetHashInner(0));
         return offset - initial_count;
      }
      else {
         // No conversion required.                                     
         // Gather the number of all elements and types.                
         // Empty containers can't change type. If one of the type      
         // changes raises a conflict, this function will throw.        
         ::std::vector<size_t> reduced;
         size_t counter = 0;
         ThisCom::PrepareForMerging(FWDIntent(a1), counter, reduced);
        (ThisCom::PrepareForMerging(FWDIntent(an), counter, reduced), ...);
         if (reduced.empty())
            return 0;

         const size_t unique_count = reduced.size();
         // Keep the iterator readable after the last selected element. 
         reduced.emplace_back(counter);
         
         // Reallocate/branch out                                       
         size_t const lhs_count = self.GetCount();
         size_t const all_count = lhs_count + unique_count;
         self.BranchOut(all_count);
         
         // Insert the new                                              
         size_t const* it = reduced.data();
         counter = 0;

         if constexpr (CT::IndexedLinearly<C>) {
            // Insert as a sequence at the back of the memory           
            auto to = self.GetHandle().ForceMutable() + lhs_count;
            try {
               MergeInnerLinear(to, it, counter, LglsFwd(a1));
              (MergeInnerLinear(to, it, counter, LglsFwd(an)), ...);
            }
            catch (...) {
               // Account for throws inside constructors                
               const ptrdiff_t inserted = it - reduced.data();
               self.SetCountInner(inserted);

               if constexpr (CT::NullTerminated<C>)
                  memset(to.GetRaw(), 0, 1);
               throw;
            }
         }
         else {
            // Insert in a hash table                                   
            static_assert(not CT::NullTerminated<C>,
               "Hash tables can't be null-terminated");

            try {
               ThisCom::MergeInnerTable1D(it, counter, LglsFwd(a1));
              (ThisCom::MergeInnerTable1D(it, counter, LglsFwd(an)), ...);
            }
            catch (...) {
               // Account for throws inside constructors                
               const ptrdiff_t inserted = it - reduced.data();
               self.SetCountInner(inserted);
               throw;
            }
         }

         self.SetCountInner(all_count);
         if constexpr (CT::NullTerminated<C>)
            memset((self.GetHandle() + all_count).GetRaw(), 0, 1);
         if_available(self.SetHashInner(0));
         return unique_count;
      }
   }

   /// MARK: Merge inside table                                               
   /// Insert first argument if the elements don't exist in the table yet.    
   /// Emplace the rest of the arguments in all shared dimensions. If only    
   /// first argument is available, default-initialize the rest, or fail.     
   /// Supports intents.                                                      
   ///   @param a1, an elements for each dimension, first being the key       
   ///   @return a multidimensional handle to the inserted/found entry        
   ///   @attention doesn't support arrays or any kind of unfolding           
   TEMPLATE template<class A1, class...AN, CT::IndexedHashTable C> requires CT::Multidimensional<C>
   auto LGLSCOM::Merge(this C& self, A1&& a1, AN&&...an) -> DecideHandle<C> {
      static_assert(CT::ContainsMany<C>,
         "Container should support multiple elements");
      static_assert(not CT::NullTerminated<C>,
         "Hash tables can't be null-terminated");

      size_t const lhs_count = self.GetCount();
      if (lhs_count != 0) {
         auto found = self.template TableSearch<ID>(DeintCast(a1));
         if (found)
            return found;
      }

      // Check types (and set them if not typed yet)                    
      self.DeduceType(LglsFwd(a1), LglsFwd(an)...);
      /*self.AbsorbType(Copy(a1));
     (self.AbsorbType(Copy(an)), ...);*/
      
      // Reallocate/branch out                                          
      size_t const all_count = lhs_count + 1;
      self.BranchOut(all_count);
      
      // Insert in a hash table                                         
      auto handle = ThisCom::MergeInnerTableMD(LglsFwd(a1), LglsFwd(an)...);
      self.SetCountInner(all_count);
      if_available(self.SetHashInner(0));
      return handle;
   }

   /// MARK: Merge every entry of one table into another                      
   /// Insert each element if the elements don't exist in the table yet.      
   /// Nothing will get inserted, if the first dimension already exists.      
   /// Supports intents.                                                      
   ///   @param other container to merge                                      
   ///   @return the number of inserted elements                              
   TEMPLATE template<CT::Container C>
   auto LGLSCOM::MergeRange(this C& self, CT::Container auto&& other) -> size_t {
      size_t const prev_size = self.GetCount();
      DeintCast(other).Apply([&](auto& h) {
         self.Merge(NestIntentOf(other, h));
      });
      return self.GetCount() - prev_size;
   }
   
   /// MARK: Merge every entry of one table into another                      
   /// Insert each element if the elements don't exist in the table yet.      
   /// If the first dimension already exists, the conflict resolver will      
   /// be executed. Supports intents.                                         
   ///   @param other container to merge                                      
   ///   @param conflict custom merge routine in case key already exists      
   ///      Example: [](auto&& old_value, auto&& new_value) { ... }           
   ///   @return the number of inserted elements                              
   TEMPLATE template<CT::Multidimensional C>
   auto LGLSCOM::MergeRange(this C& self, CT::Container auto&& other, auto&& conflict) -> size_t {
      size_t const prev_size = self.GetCount();
      DeintCast(other).Apply([&](auto& h) {
         auto found = self.Find(h.GetKeyHandle());
         if (found)
            conflict(*found.GetValHandle(), NestIntentOf(other, *h.GetValHandle()));
         else {
            self.Merge(NestIntentOf(other, h.GetKeyHandle()),
                       NestIntentOf(other, h.GetValHandle()));
         }
      });
      if_available(self.SetHashInner(0));
      return self.GetCount() - prev_size;
   }
   
   /// MARK: PrepareForMerging                                                
   /// Helper function that gathers the number of elements and types.         
   /// 'a' is checked if already exists either in 'self' or in 'a' itself     
   /// if array. Only non-duplicates will be merged.                          
   ///   @attention operates in all relevant dimensions simultaneously        
   ///   @attention if `a` is a pointer that is being cloned, we can avoid    
   ///      searching for it altogether, because it is guaranteed             
   ///      that a new unique pointer will be generated, unless `nullptr`.    
   TEMPLATE template<class C, CT::Intent A>
   void LGLSCOM::PrepareForMerging(this C& self, A&& a, size_t& counter, ::std::vector<size_t>& out_count) {
      if constexpr (CT::Handle<A>) {
         // Inserting handles                                           
         if constexpr (CT::Cloned<A>) {
            if constexpr (CT::TypeErased<A>) {
               if (a->IsSparse()) {
                  auto ptr = a->template As<void*>();
                  if (ptr == nullptr and self.Contains(ptr)) {
                     ++counter;
                     return;
                  }
               }
               else if (self.Contains(a.what)) {
                  ++counter;
                  return;
               }
            }
            else {
               if constexpr (CT::Sparse<TypeOf<A>>) {
                  if (*a.what == nullptr and self.Contains(a.what)) {
                     ++counter;
                     return;
                  }
               }
               else {
                  if (self.Contains(a.what)) {
                     ++counter;
                     return;
                  }
               }
            }
         }
         else {
            if (self.Contains(a.what)) {
               ++counter;
               return;
            }
         }

         self.AbsorbType(Copy(a));
         out_count.emplace_back(counter);
         ++counter;
      }
      else if constexpr (CT::BoundedArray<A>) {
         using Element = CT::RemoveAllBoundedArrays<A>;
         ::std::vector<Element const*> seen;
         auto prepare = [&](auto&& recurse, auto& element) -> void {
            if constexpr (CT::BoundedArray<decltype(element)>) {
               for (auto& child : element)
                  recurse(recurse, child);
            }
            else {
               bool duplicate = false;
               if constexpr (not CT::Cloned<A> or not CT::Sparse<decltype(element)>) {
                  duplicate = self.Contains(element);
                  if (not duplicate) {
                     for (auto previous : seen) {
                        if (*previous == element) {
                           duplicate = true;
                           break;
                        }
                     }
                  }
               }
               else if (element == nullptr) {
                  duplicate = self.Contains(element);
                  if (not duplicate) {
                     for (auto previous : seen) {
                        if (*previous == element) {
                           duplicate = true;
                           break;
                        }
                     }
                  }
               }

               if (not duplicate) {
                  self.DeduceType(element);
                  out_count.emplace_back(counter);
                  seen.emplace_back(&element);
               }
               ++counter;
            }
         };
         prepare(prepare, a.what);
      }
      else {
         // Inserting element                                           
         if constexpr (CT::Cloned<A> and CT::Sparse<A>) {
            if (a.what == nullptr and self.Contains(a.what)) {
               ++counter;
               return;
            }
         }
         else {
            if (self.Contains(a.what)) {
               ++counter;
               return;
            }
         }

         self.DeduceType(LglsFwd(a));
         out_count.emplace_back(counter);
         ++counter;
      }
   }
   
   /// MARK: ConvertMergeInner                                                
   TEMPLATE template<class C, class T>
   void LGLSCOM::ConvertMergeInner(this C& self, size_t& at, T&& a) {
      using I  = IntentOf(a);
      using IT = CT::RemoveAllBoundedArrays<I>;
      static_assert(CONVERT and not Same<TypeOf<C>, IT>,
         "Use MergeInnerLinear instead");
   
      C converted;
      if constexpr (CT::BoundedArray<T>) {
         for (size_t i = 0; i < ExtentOf<T>; ++i)
            Langulus::Serialize(DeintCast(a)[i], converted);
      }
      else Langulus::Serialize(DeintCast(a), converted);

      at += ThisCom::MergeRangeAt(at, Abandon {converted});
   }

   /// MARK: MergeInnerLinear                                                 
   /// A deeply unsafe function, that places 'a' at handle 'to'               
   /// and moves handle further. Supports T being a bounded array.            
   /// Does not perform conversion.                                           
   ///   @attention works in all dimensions at once                           
   TEMPLATE template<CT::Handle H, class T>
   void LGLSCOM::MergeInnerLinear(H& to, size_t const*& it, size_t& counter, T&& a) {
      using I  = IntentOf(a);
      using IT = CT::RemoveAllBoundedArrays<T>;
      static_assert(not CONVERT or Same<TypeOf<H>, IT>,
         "Use ConvertMergeInner instead");

      if constexpr (CT::BoundedArray<T>) {
         for (size_t i = 0; i < ExtentOf<T>; ++i) {
            if constexpr (CT::Copied<I>)
               MergeInnerLinear(to, it, counter, Refer(DeintCast(a)[i]));
            else
               MergeInnerLinear(to, it, counter, I::Nest(DeintCast(a)[i]));
         }
      }
      else {
         if (*it == counter) {
            Id::ForEach([&]<Cid D>{
               if constexpr (CT::Copied<I>)
                  to.template EmplaceWithIntent<D>(Refer(LglsFwd(a)));
               else
                  to.template EmplaceWithIntent<D>(FWDIntent(a));
            });

            ++to;
            ++it;   
         }
         
         ++counter;
      }
   }

   /// MARK: MergeInnerTable1D                                                
   /// Inserts 'a' into a hash set at the appropriate bucket. Supports T      
   /// being a bounded array. Does not perform conversion.                    
   ///   @attention designed to work in one-dimensional containers            
   TEMPLATE template<class C, class T> requires (not CT::Multidimensional<C>)
   void LGLSCOM::MergeInnerTable1D(this C& self, size_t const*& it, size_t& counter, T&& a) {
      using I  = IntentOf(a);
      using IT = CT::RemoveAllBoundedArrays<T>;
      static_assert(not CONVERT or Same<TypeOf<C>, IT>,
         "Use ConvertMergeInnerTable1D instead"); //TODO function not implemented yet

      if constexpr (CT::BoundedArray<T>) {
         for (size_t i = 0; i < ExtentOf<T>; ++i) {
            if constexpr (CT::Copied<I>)
               ThisCom::MergeInnerTable1D(it, counter, Refer(DeintCast(a)[i]));
            else
               ThisCom::MergeInnerTable1D(it, counter, I::Nest(DeintCast(a)[i]));
         }
      }
      else {
         if (*it == counter) {
            //decltype(auto) element = DeintCast(a);
            if constexpr (CT::Copied<I>)
               self.TableEmplace(Refer(LglsFwd(a)));
            else
               self.TableEmplace(FWDIntent(a));
            ++it;
         }
         
         ++counter;
      }
   }

   /// MARK: MergeInnerTableMD                                                
   /// Inserts 'd1' into a hash map at the appropriate bucket. Emplaces       
   /// all 'dn' under the same bucket, in each dimension. Dimensions with     
   /// missing argument are default-initialized, or error out. Does not       
   /// perform conversion.                                                    
   ///   @attention operates on all dimensions at once                        
   ///   @attention assumes the key doesn't exist in the map yet              
   ///   @attention assumes there's at least one free slot in the map         
   TEMPLATE template<CT::Multidimensional C, class D1, class...DN>
   auto LGLSCOM::MergeInnerTableMD(this C& self, D1&& d1, DN&&...dn) -> DecideHandle<C> {
      static_assert(sizeof...(SHARED) >= sizeof...(DN), "Too many arguments");
      static_assert(not CONVERT or Same<TypeOf<C, ID>, CT::RemoveAllBoundedArrays<D1>>,
         "Use ConvertMergeInnerTableMD instead" //TODO function not implemented yet
      ); 

      size_t offset;
      if constexpr (CT::Copied<IntentOf(d1)>)
         offset = self.TableEmplace(Refer(LglsFwd(d1)));
      else
         offset = self.TableEmplace(FWDIntent(d1));

      // At this point only the key is emplaced.                        
      //TODO the value may or may not be default-initialized here. it depends
      //TODO on whether it was lazily inserted (uninitialized) or force-inserted (defaulted)
      //TODO if value type had some default-initalized heap, this would mean leak
      auto h = self.GetHandle().ForceMutable() + offset;
      constexpr size_t overlapped_count
         = sizeof...(DN) < sizeof...(SHARED) ? sizeof...(DN)
                                             : sizeof...(SHARED);

      // Emplace available, key not included                            
      LglsSequence(overlapped_count, {
         static_assert(not CONVERT
            or ((Same<TypeOf<C, Id::template At<I+1>>, CT::RemoveAllBoundedArrays<DN>>) and ...),
            "Use ConvertMergeInnerTableMD instead" //TODO function not implemented yet
         );
         (h.template GetSlice<Id::template At<I+1>>()
            .EmplaceWithIntent(FWDIntent(dn)), ...);
      });

      // Default the rest                                               
      LglsSequence(sizeof...(SHARED) - overlapped_count, {
         (h.template GetSlice<Id::template At<I+1+overlapped_count>>()
            .EmplaceDefault(), ...);
      });
      return h;
   }
}

#undef TEMPLATE
#undef LGLSCOM
#undef ThisCom
