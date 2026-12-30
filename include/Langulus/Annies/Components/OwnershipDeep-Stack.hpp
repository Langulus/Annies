///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "OwnershipDeep-Emergent.hpp"
#include <algorithm>
#include <array>


namespace Langulus::Annies::Component
{
   /// Owns the allocation entries for a single stack-stored pointer.         
   /// Stores one entry inline for each level of pointer indirection.         
   ///   @tparam T the stored pointer type                                    
   ///   @tparam ID the data provider whose entries are stored here           
   template<class T, Cid ID>
   struct OwnershipDeepStack : OwnershipDeepEmergent<StrongOwnership, true, ID> {
      #define ThisCom self.OwnershipDeepStack<T, ID>

      static_assert(::std::is_pointer_v<T>, "Expected an ordinary pointer type");
      using StackRequest = ::std::array<AllocationPtr, IndirectsOf<T>>;

      template<Cid SID = ID> requires (SID == ID)
      constexpr auto GetEntries(this auto const& self) noexcept {
         return ThisCom::GetEntriesInner();
      }

   protected:
      LglsComOwnershipDeepEmergent(friend);
      LglsComEmplacement(friend);

      template<Cid SID = ID> requires (SID == ID)
      constexpr auto GetEntriesInner(this auto& self) noexcept {
         return self.template AccessStack<OwnershipDeepStack>().data();
      }

      constexpr void ConstructDefault(this auto& self) noexcept {
         self.template AccessStack<OwnershipDeepStack>().fill(nullptr);
      }

      template<class SELF, CT::Intent I>
      void ConstructFrom(this SELF& self, I&& intent) {
         ThisCom::ConstructDefault();
         if (self.IsEmpty())
            return;

         // Only matching stack components transfer ownership directly on move.
         using Source = Decay<Deint<I>>;
         constexpr bool transfer = ::std::is_base_of_v<OwnershipDeepStack, Source>
            and (CT::Moved<I> or CT::Abandoned<I>);
         if constexpr (not CT::Disowned<I> and requires { intent->template GetEntries<ID>(); }) {
            if (const auto entries = intent->template GetEntries<ID>())
               ::std::copy_n(entries, IndirectsOf<T>, ThisCom::GetEntriesInner());
         }
         if constexpr (not transfer)
            ThisCom::Keep();
      }
   };

   #undef ThisCom
}
