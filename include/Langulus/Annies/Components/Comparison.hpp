///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "../Container.hpp"
#include <Langulus/IntentOf.hpp>
#include "Langulus/CT/Serializer.hpp"
#include <Langulus/CT/Character.hpp>
#include <Langulus/CT/Comparable.hpp>
#include <Langulus/CT/Convertible.hpp>
#include <Langulus/CT/Index.hpp>
#include <Langulus/CT/Text.hpp>
#include <Langulus/CT/Unfold.hpp>
#include <Langulus/CT/Deep.hpp>
#include <Langulus/MetaData.hpp>

#define LglsVerboseEnabled 0 or LANGULUS_META_VERBOSITY_MASTER_SWITCH()
#include <Langulus/Logger/ToggleVerbose.hpp>


namespace Langulus::Annies
{
   struct Text;
}

namespace Langulus::Annies::Component
{
   ///                                                                        
   /// Implements comparison for containers. This includes functions for      
   /// searching and pattern-matching.                                        
   ///   @tparam CONVERT whether to serialize as self before comparing range. 
   ///      Useful for byte and text containers. Use 'false' to compare       
   ///      without serialization.                                            
   ///   @tparam HASH whether to compare hashes before elements. This is      
   ///      mostly useful when hash is cachable, otherwise kind of pointless. 
   ///   @tparam ID, SHARED heaps/stacks we're comparing                      
   template<bool CONVERT, bool HASH, Cid ID, Cid...SHARED>
   struct Comparison {
      using CTTI_Component = Yup;
      using CTTI_ReflectAs = void;
      using Id = Values<ID, SHARED...>;
      
      static constexpr int  ComponentPrecedence = 3000;
      static constexpr bool Shared = (sizeof...(SHARED) > 0);
      template<Cid SID>
      static constexpr bool Relevant = Id::template Contains<SID>;

   private:
      LglsComMerging(friend);

      template<CT::Container C>
      using Count = typename Deref<C>::CountType;

      template<CT::Container C>
      using Ordering = Tif<CT::TypeErased<C>, Compared, ::std::partial_ordering>;

   public:
      /// MARK: CompareEqual                                                  
      /// Compare two containers for equality.                                
      /// This has much greater performance when hashed.                      
      ///   @attention compares all shared dimensions at once                 
      ///   @param lhs left container                                         
      ///   @param rhs right container                                        
      ///   @return true if the two containers are identical                  
      template<Cid SID = ID, CT::Container LHS, CT::Container RHS>
      constexpr bool CompareEqual(this LHS const& lhs, RHS const& rhs)
      requires (Relevant<SID> and CT::NoIntent<RHS>);
      
      /// MARK: Compare                                                       
      /// Three-way compare two containers                                    
      ///   @attention compares all shared dimensions at once                 
      ///   @attention this doesn't benefit from hashing and will three-way   
      ///      compare all elements until short-circuited                     
      ///   @return the ordering result                                       
      template<CT::Container LHS, CT::Container RHS> requires CT::NoIntent<RHS>
      constexpr auto Compare(this LHS const& lhs, RHS const& rhs) -> Compared;

      /// MARK: CompareOneEqual                                               
      /// Equality-compare with the first contained element                   
      ///   @attention compares only the main dimension                       
      ///   @param rhs the value to compare against                           
      ///   @return true if elements are the same                             
      template<CT::Container C, CT::NoIntent RT>
      constexpr bool CompareOneEqual(this C const& self, const RT& rhs);

      /// MARK: CompareOne                                                    
      /// Three-way compare with the first contained element                  
      ///   @attention compares only the main dimension                       
      ///   @attention this doesn't benefit from hashing                      
      ///   @param rhs the value to compare against                           
      ///   @return true if elements are the same                             
      template<CT::Container C, CT::NoIntent RT>
      constexpr auto CompareOne(this C const& self, const RT& rhs) -> Ordering<C>;

      /// MARK: CompareOneEqualEx                                             
      /// Equality-compare with the first contained element                   
      ///   @attention compares only the main dimension                       
      ///   @param rhs the value to compare against                           
      ///   @return true if elements are the same                             
      template<CT::Container C, CT::ContainsOne RT> requires CT::NoIntent<RT>
      constexpr bool CompareOneEqualEx(this C const& self, const RT& rhs);

      /// MARK: CompareOneEx                                                  
      /// Three-way compare with the first contained element                  
      ///   @attention compares only the main dimension                       
      ///   @attention this doesn't benefit from hashing                      
      ///   @param rhs the value to compare against                           
      ///   @return true if elements are the same                             
      template<CT::Container C, CT::ContainsOne RT> requires CT::NoIntent<RT>
      constexpr auto CompareOneEx(this C const& self, const RT& rhs) {
         using RELEVANT = typename Id::template Intersect<typename RT::Dimensions>;

         if_constexpr_type_erased(C, RT) {
            if (self.GetCount() != 1)
               return Compared::Unordered;

            auto result = Compared::Unordered;
            auto rhs_handle = rhs.GetHandle();
            RELEVANT::ForEachAnd([&self, &rhs_handle, &result]<Cid D> {
               auto type = self.template GetType<D>();
               if (not type.IsSame(rhs_handle.template GetType<D>())
               or  not type.GetComparer())
                  return false; // Short circuit                        
               
               // Continue comparing until a dimension differs          
               result = self.template CompareOneInner<D>(rhs_handle);
               return result == Compared::Equal or result == Compared::Equivalent;
            });
            return result;
         }
         #if not LANGULUS(FORCE_TYPE_ERASURE)
         else {
            if (self.GetCount() != 1)
               return ::std::partial_ordering::unordered;
            
            auto result = ::std::partial_ordering::unordered;
            auto rhs_handle = rhs.GetHandle();
            RELEVANT::ForEachAnd([&self, &rhs_handle, &result]<Cid D> {
               // Continue comparing until a dimension differs          
               result = self.template CompareOneInner<D>(rhs_handle);
               return result == ::std::partial_ordering::equivalent;
            });
            return result;
         }
         #endif
      }

      /// MARK: CompareHashes                                                 
      /// Compare hashes of two containers.                                   
      /// Most useful when hashes are cached, as it will otherwise force      
      /// HashRecompute every time this comparison happens.                   
      ///   @attention compares all shared dimensions at once                 
      ///   @return true if hashes are the same                               
      template<CT::Container LHS, CT::Container RHS> requires CT::NoIntent<RHS>
      constexpr bool CompareHashes(this LHS const& lhs, RHS const& rhs)
      requires (HASH and requires { lhs.GetHash(); rhs.GetHash(); });
      
      /// Count the number of matching elements at the front of two containers
      ///   @param other the container to compare against                     
      ///   @return the number of matching elements                           
      template<CT::Container C1, CT::Container C2> requires CT::NoIntent<C2>
      auto Matches(this const C1& self, const C2& other) noexcept -> size_t;

      /// Count the number of matching elements at the front of two containers
      /// Use a lambda of the form [](auto const& lhs, auto const& rhs) for   
      /// the comparison.                                                     
      ///   @param other the container to compare against                     
      ///   @param compare_func the comparison function                       
      ///   @return the number of matching elements                           
      template<CT::Container C1, CT::Container C2> requires CT::NoIntent<C2>
      auto MatchesExt(this const C1& self, const C2& other, auto&& compare_func) noexcept -> size_t;

      /*template<CT::Container C1, CT::Container C2>
      requires (CT::NoIntent<C2> and CT::Character<TypeOf<C1>, TypeOf<C2>>)
      auto MatchesLoose(this const C1&, const C2&) noexcept -> size_t;

      template<CT::Container C1, CT::Container C2>
      requires (CT::NoIntent<C2> and CT::Character<TypeOf<C1>, TypeOf<C2>>)
      bool CompareLoose(this const C1&, const C2&) noexcept;*/

      /// MARK: Find                                                          
      /// Get a handle to a matching item                                     
      ///   @attention compares only the chosen dimension                     
      ///   @param item the item to search for                                
      ///   @param cookie resume search from a given index                    
      ///   @return handle of the found item                                  
      template<bool REVERSE = false, Cid SID = ID, CT::ContainsMany C, CT::NoIntent T>
      requires (CT::Contiguous<C> or not REVERSE)
      auto Find(this C&& self, T const& item, size_t cookie = 0) assumptious
      -> DecideHandle<C>;

      /// MARK: FindReverse                                                   
      /// Get a handle to a matching item in reverse                          
      ///   @attention compares only the chosen dimension                     
      ///   @param item the item to search for                                
      ///   @param cookie resume search from a given index                    
      ///   @return handle of the found item                                  
      template<Cid SID = ID, CT::ContainsMany C, CT::NoIntent T> requires CT::Contiguous<C>
      auto FindReverse(this C&& self, T const& item, size_t cookie = 0) assumptious
      -> DecideHandle<C>;
      
      /// MARK: FindEx                                                        
      /// Get a handle to a matching multidimensional pattern                 
      ///   @attention compares all shared dimensions                         
      ///   @param tuple the multidimensional item to search for              
      ///   @param cookie resume search from a given index                    
      ///   @return the handle of the found item                              
      template<bool REVERSE = false, CT::ContainsMany C, CT::NoIntent T>
      requires (CT::ContainsOne<T> and (CT::Contiguous<C> or not REVERSE))
      auto FindEx(this C&& self, T const& item, size_t cookie = 0) assumptious
      -> DecideHandle<C>;

      /// MARK: FindExReverse                                                 
      /// Get a handle to a matching multidimensional pattern in reverse      
      ///   @attention compares all shared dimensions                         
      ///   @param tuple the multidimensional item to search for              
      ///   @param cookie resume search from a given index                    
      ///   @return the handle of the found item                              
      template<CT::ContainsMany C, CT::NoIntent T>
      requires (CT::ContainsOne<T> and CT::Contiguous<C>)
      auto FindExReverse(this C&& self, T const& item, size_t cookie = 0) assumptious
      -> DecideHandle<C>;

      /// Find a matching sequence of one or more matching elements           
      ///   @attention compares only the chosen dimension                     
      ///   @tparam REVERSE true to perform search in reverse                 
      ///   @param range sequence of items to search for                      
      ///   @param cookie resume search from a given index                    
      ///   @return handle of the found item                                  
      template<bool REVERSE = false, Cid SID = ID, CT::ContainsMany C, CT::ContainsMany T>
      requires (CT::NoIntent<T> and CT::IndexedLinearly<C, T>)
      auto FindRange(this C const& self, T const& range, size_t cookie = 0) assumptious 
      -> DecideHandle<C>;

      /// MARK: Contains                                                      
      /// Check if the container contains an element                          
      ///   @attention compares only the main dimension                       
      ///   @param A1 the item to search for                                  
      ///   @return true if item was found in the main dimension              
      template<CT::Container C, CT::NoIntent A1>
      bool Contains(this C const& self, A1 const& a1);

      /// MARK: ContainsRange                                                 
      /// Check if the container contains a sequence of elements              
      ///   @attention compares only the main dimension                       
      ///   @param A1 the sequence of items to search for                     
      ///   @return true if item was found in the main dimension              
      template<CT::ContainsMany C, CT::NoIntent A1>
      bool ContainsRange(this C const& self, A1 const& a1);

      /// MARK: ContainsEx                                                    
      /// Check if the container contains an element in each shared dimension 
      ///   @attention compares all shared dimensions                         
      ///   @param tuple the items that need to exist together                
      ///   @return true if all provided dimensions are found together        
      template<CT::Container C, CT::NoIntent A> requires CT::ContainsOne<A>
      bool ContainsEx(this C const& self, A const& tuple);

      /// MARK: <=>                                                           
      ///   @attention compares all shared dimensions at once                 
      template<CT::NotHandle LHS, CT::NoIntent RHS> requires CT::CompatibleDimensions<LHS, RHS>
      constexpr auto operator <=> (this LHS const& lhs, RHS const& rhs) assumptious {
         if constexpr (Same<LHS, RHS>)
            return lhs.Compare(rhs);
         else if constexpr (CT::DeepDense<RHS>) {
            LglsAssumeUser((CT::Typed<LHS> and Same<TypeOf<LHS>, TypeOf<RHS>>),
               "Ambiguous use of three-way comparison "
               "- you should use either Compare (if you want to compare "
               "containers) or CompareOne (if you want to compare the "
               "first item) in order to clearly state your intent. "
               "Compare will be used by default!"
            );
            return lhs.Compare(rhs);
         }
         else return lhs.CompareOne(rhs);
      }

      /// Handles compare only their first pointers                           
      template<CT::Handle LHS, CT::NoIntent RHS> requires CT::CompatibleDimensions<LHS, RHS>
      constexpr auto operator <=> (this LHS const& lhs, RHS const& rhs) noexcept {
         return lhs.GetRaw() <=> rhs.GetRaw();
      }

      /// MARK: ==                                                            
      ///   @attention compares all shared dimensions at once                 
      template<CT::NotHandle LHS, CT::NoIntent RHS> requires CT::CompatibleDimensions<LHS, RHS>
      constexpr bool operator == (this LHS const& lhs, RHS const& rhs) assumptious {
         if constexpr (Same<LHS, RHS>)
            return lhs.CompareEqual(rhs);
         else if constexpr (CT::DeepDense<RHS>) {
            LglsAssumeUser((CT::Typed<LHS> and Same<TypeOf<LHS>, TypeOf<RHS>>),
               "Ambiguous use of equality comparison "
               "- you should use either CompareEqual (if you want to compare "
               "containers) or CompareOneEqual (if you want to compare the "
               "first item) in order to clearly state your intent. "
               "CompareEqual will be used by default!"
            );
            return lhs.CompareEqual(rhs);
         }
         else return lhs.CompareOneEqual(rhs);
      }

      /// Handles compare only their first pointers                           
      template<CT::Handle LHS, CT::NoIntent RHS> requires CT::CompatibleDimensions<LHS, RHS>
      constexpr bool operator == (this LHS const& lhs, RHS const& rhs) noexcept {
         return lhs.GetRaw() == rhs.GetRaw();
      }

   protected:
      /// MARK: Protected                                                     
      /// Find a single element's index inside container (inner)              
      ///   @tparam REVERSE true to perform search in reverse                 
      ///   @attention assumes container is not empty                         
      ///   @attention assumes that container is of the same comparable type  
      ///   @attention operates on a single dimension at a time               
      ///   @attention works in linearly indexed containers only              
      ///   @param item the item to search for                                
      ///   @param cookie resume search from a given index                    
      ///   @return handle of the found item                                  
      template<bool REVERSE = false, Cid SID = ID, CT::IndexedLinearly C, CT::NoIntent T>
      auto FindInner(this C&& self, T const& item, size_t cookie) assumptious
      -> DecideHandle<C> requires Relevant<SID>;

      /// Equality-compare with the first contained element                   
      ///   @attention compares one dimension at a time                       
      ///   @attention assumes container is if type 'RT' and not empty        
      ///   @param rhs the value to compare against                           
      ///   @return true if elements are the same                             
      template<Cid SID, class C, CT::NoIntent RT>
      constexpr bool CompareOneEqualInner(this C const& self, const RT& rhs);
      
      /// Equality-compare with the first contained element                   
      ///   @attention compares one dimension at a time                       
      ///   @attention assumes container is if type 'RT' and not empty        
      ///   @param rhs the value to compare against                           
      ///   @return true if elements are the same                             
      template<Cid SID, class C, CT::NoIntent RT>
      constexpr auto CompareOneInner(this C const& self, const RT& rhs) -> Ordering<C>;
   };
}

#include <Langulus/Logger/DisableVerbose.hpp>
