///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "Handle.hpp"
#include "Annies/Components/Typed-Stack.hpp"
#include "Annies/Components/Heap-Movable.hpp"
#include "Annies/Components/Ownership-Stack.hpp"
#include "Annies/Components/Count-Static.hpp"
#include "Annies/Components/Reserve-Emergent.hpp"
#include "Annies/Components/OwnershipDeep-Heap.hpp"
#include "Annies/Components/Hash-Emergent.hpp"
#include "Annies/Components/Deepening.hpp"
#include "Annies/Components/Emplacement.hpp"
#include "Annies/Components/Assignment.hpp"
#include "Annies/Components/Removal.hpp"
#include "Annies/Components/Conversion.hpp"
#include "Annies/Components/Comparison.hpp"
#include "Annies/Components/State-Stack.hpp"
#include "Annies/States/Future.hpp"
#include "Annies/States/Past.hpp"
#include "Annies/States/Compressed.hpp"
#include "Annies/States/Encrypted.hpp"
#include "Annies/States/Tracked.hpp"
#include "Annies/States/Disowned.hpp"

#include <Langulus/MetaConst.hpp>


namespace Langulus::Annies::Inner
{
   using AnyBase = Com::Container<
      Com::State::Disowned<>,          // Allows disownment             
      Com::State::Future<>,            // Allows future linking         
      Com::State::Past<>,              // Allows past linking           
      Com::TypedStack<DMeta>,          // Type-erased                   
      Com::HeapMovable<>,              // Pointer to heap memory        
      Com::CountStatic<1u>,            // Statically sized to 1         
      Com::ReserveEmergent<>,          // Reserve derived from alloc    
      Com::OwnershipStack<>,           // Allocation is referenced      
      Com::OwnershipDeepHeap<>,        // Sparse elements are referenced
      Com::HashEmergent<>,             // Hash is retrieved from item   
      Com::Deepening<Many>,            // Makes container deep          
      Com::Emplacement<>,              // Allows emplacement            
      Com::Assignment<>,               // Allows assignment             
      Com::Removal<>,                  // Allows clear/reset            
      Com::Conversion<>,               // Allows conversion             
      Com::Comparison<>                // Allows comparisons            
   >;
}

namespace Langulus::Annies
{
   ///                                                                        
   /// A type-erased container of size 1.                                     
   /// This is the most universal and feature-complete container, that        
   /// supports all kinds of data states: compression, encryption, linking,   
   /// and so on. For a slightly smaller and faster representation, consider  
   /// using Own or Ref instead. If you want to contain a number of similar   
   /// elements use Many instead.                                             
   struct Any : Inner::AnyBase {
      using CTTI_ReflectAs = Any;
      using Base           = Inner::AnyBase;

      constexpr Any() noexcept {
         this->ConstructDefault();
      }
      constexpr Any(Any const& other) {
         this->Absorb(Refer(other));
      }
      constexpr Any(Any&& other) noexcept  {
         this->Absorb(Move(other));
      }
      constexpr ~Any() noexcept {
         this->Destroy();
      }

      /// Construction that either absorbs the provided container, or         
      /// emplaces A in the container                                         
      template<Disambiguate A>
      constexpr Any(A&& argument) {
         if constexpr (CT::ContainsOne<A>) {
            LglsAssumeUser(Same<Deint<A>, Any>,
               "Ambiguous use of construction "
               "- you should use tag-dispatch with first argument either Absorb "
               "(if you want to overwrite the container itself) or Piecewise "
               "(if you want to overwrite the first item) in order to clearly "
               "state your intent. Absorb will be used by default!"
            );
            this->Absorb(LglsFwd(argument));
         }
         else this->EmplaceConstruct(LglsFwd(argument));
      }
      
      /// Construction that absorbs the provided container                    
      template<class A>
      constexpr Any(Inner::Absorb, A&& argument) {
         this->Absorb(LglsFwd(argument));
      }
      
      /// Construction that emplaces A inside                                 
      template<class A>
      constexpr Any(Inner::Piecewise, A&& argument) {
         this->EmplaceConstruct(LglsFwd(argument));
      }
      
      /// Assignment                                                          
      constexpr Any& operator = (Any const& other) {
         return this->AssignAbsorb(Refer(other));
      }
      constexpr Any& operator = (Any&& other) noexcept {
         return this->AssignAbsorb(Move(other));
      }
      
      template<class A>
      constexpr Any& operator = (A&& argument) {
         if constexpr (CT::ContainsOne<A>) {
            LglsAssumeUser(Same<Deint<A>, Any>,
               "Ambiguous use of assignment "
               "- you should use either AssignAbsorb (if you want to overwrite "
               "the container itself) or Assign (if you want to overwrite the "
               "first item) in order to clearly state your intent. "
               "AssignAbsorb will be used by default!"
            );
            return this->AssignAbsorb(LglsFwd(argument));
         }
         else return this->Assign(LglsFwd(argument));
      }

      using Com::Comparison<>::operator <=>;
      using Com::Comparison<>::operator ==;

      /// Create an empty container from a dynamic type and state             
      ///   @param type type of the container                                 
      ///   @param states optional states of the container                    
      ///   @return the new container instance                                
      static Any Typed(DMeta type, int states = 0) {
         Any result;
         result.SetType(type);
         result.SetState(states);
         return result;
      }
   
      static Any Typed(CT::Container auto const& typed, int states = 0) {
         Any result;
         result.SetType(typed.GetType());
         result.SetState(states);
         return result;
      }
   
      /// Create an empty container by copying another container's state      
      ///   @attention only the unconstrained state is copied                 
      ///   @param states states of the container                             
      ///   @param additional additional states of the container              
      ///   @return the new container instance                                
      static Any CopyStates(CT::Container auto const& states, int additional = 0) {
         Any result;
         result.SetState(states.GetState() | additional);
         return result;
      }

      /// Make a container with a missing past state and optional filter      
      /// at runtime, using reflected token                                   
      ///   @param tokens... reflected tokens (only last one is used)         
      ///   @return a container marked as missing past with chosen filters    
      template<class...ST, CT::Text...T>
      static Any Past(T&&...tokens) {
         static_assert(sizeof...(ST) + sizeof...(T) == 1,
            "Use Many to contain more than one filter");

         Any result;
         result.EnablePast();
         ((result = MetaOf<ST>()), ...);
         
         if constexpr (sizeof...(tokens)) {
            #if LANGULUS_FEATURE(MANAGED_REFLECTION)
               auto push = [&result](RTTI::DefinitionData const* meta) {
                  LglsAssert(meta, "Missing meta for past filter");
                  result = DMeta {meta};
               };
               (push(RTTI::Registry::GetMetaDataByToken(tokens)), ...);
            #else
               LglsError("Adding filters by token is possible only when managed reflection is enabled");
            #endif
         }
         return result;
      }

      /// Make a container with a missing future state and optional filter    
      /// at runtime, using reflected tokens                                  
      ///   @param tokens... reflected tokens (only last one is used)         
      ///   @return container marked as missing future with chosen filters    
      template<class...ST, CT::Text...T>
      static Any Future(T&&...tokens) {
         static_assert(sizeof...(ST) + sizeof...(T) == 1,
            "Use Many to contain more than one filter");

         Any result;
         result.EnableFuture();
         ((result = MetaOf<ST>()), ...);

         if constexpr (sizeof...(tokens)) {
            #if LANGULUS_FEATURE(MANAGED_REFLECTION)
               auto push = [&result](RTTI::DefinitionData const* meta) {
                  LglsAssert(meta, "Missing meta for future filter");
                  result = DMeta {meta};
               };
               (push(RTTI::Registry::GetMetaDataByToken(tokens)), ...);
            #else
               LglsError("Adding filters by token is possible only when managed reflection is enabled");
            #endif
         }
         return result;
      }

      /// Instantiate a reflected constant                                    
      static Any FromConstant(RTTI::CMeta c) {
         Any result;
         result.SetType(c.GetType());
         result.AllocateFresh(1);
         c.GetFiller()(result.GetRaw());
         return result;
      }
   };
}