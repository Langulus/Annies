///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "../Container.hpp"
#include "Langulus/Assume.hpp"
#include <Langulus/CT/Index.hpp>
#include <Langulus/CT/NullTerminated.hpp>
#include <Langulus/CT/Destroyable.hpp>


namespace Langulus::Annies::Component
{
   ///                                                                        
   /// Implements removal for containers. This includes Trim, Clear, Reset    
   /// and other destruction-associated services.                             
   ///   @tparam ID provider we're removing from                              
   ///   @tparam SHARED additional providers we're removing from              
   ///   @attention this component will append a silent zero byte after each  
   ///      modification of the container, if container is CT::NullTerminated.
   //TODO add bool ORDER_PRESERVING as an optimization. if order is not required, we can do 'swap & pop tactic in contiguous containers for faster removal
   template<Cid ID, Cid...SHARED>
   struct Removal {
      /// Refers back to this particular component instance through the       
      /// deduced 'this'. Just for convenience. It is #undef-ed at the end of 
      /// this file.                                                          
      #define ThisCom self.Removal<ID, SHARED...>

      using CTTI_Component = Yup;
      using CTTI_ReflectAs = void;
      using Id             = Values<ID, SHARED...>;

      static constexpr int ComponentPrecedence = 3000;

   private:
      template<CT::Container C>
      using Iterator = typename Deref<C>::Iterator;

   public:
      /// Erase all elements that match a value.                              
      /// Designed for linearly indexed containers.                           
      ///   @param value the value to match                                   
      ///   @return the number of removed elements that matched the value     
      template<CT::ContainsMany C, CT::NoIntent A>
      requires (CT::IndexedLinearly<C> and not CT::Handle<A>)
      auto Erase(this C& self, A const& value) -> size_t;

      /// Erase a handle that belongs to this container.                      
      /// Designed for linearly indexed containers.                           
      ///   @param value the handle to erase                                  
      ///   @return a handle to the previous element                          
      ///   @attention previous element might not exist before being          
      ///      incremented (when erasing the first element), so be careful.   
      template<CT::ContainsMany C, CT::NoIntent A>
      requires (CT::IndexedLinearly<C> and CT::Handle<A>)
      [[nodiscard("Make sure you reassign your interator if inside loop")]]
      A Erase(this C& self, A const& value);

      /// Erase a key from a non-linearly indexed container                   
      ///   @param key the key to search for, use a pointer to an element     
      ///      to reduce the search to a memory check.                        
      ///   @return 1 if the element was found and removed, 0 otherwise       
      template<CT::ContainsMany C, CT::NoIntent A>
      requires (not CT::IndexedLinearly<C> and not CT::Handle<A>)
      auto Erase(this C& self, A const& key) -> size_t;

      /// Erase a handle from a non-linearly indexed container                
      ///   @param key the handle to erase                                    
      ///   @return a handle to the previous table cell                       
      ///   @attention previous element might not exist before being          
      ///      incremented (when erasing the first element), so be careful.   
      template<CT::ContainsMany C, CT::NoIntent A>
      requires (not CT::IndexedLinearly<C> and CT::Handle<A>)
      A Erase(this C& self, A const& key);

      /// If key is mutable and can be reassigned, we can notify on discard   
      template<CT::ContainsMany C, CT::NoIntent A>
      requires (not CT::IndexedLinearly<C> and CT::Handle<A>)
      [[nodiscard("Make sure you reassign your iterator if inside loop")]]
      A Erase(this C& self, A& key);

      /// Erase a number of elements starting at a specific position.         
      /// Designed for linearly indexed containers.                           
      ///   @param idx the starting location                                  
      ///   @param count the number of elements to erase (1 by default)       
      ///   @return the number of removed elements                            
      template<CT::ContainsMany C> requires CT::IndexedLinearly<C>
      auto EraseAt(this C& self, CT::Index auto&& idx, size_t count = 1) -> size_t;
      
      /*template<CT::ContainsMany C>
      auto EraseDeepAt(this C&, CT::Index auto&&) -> size_t;*/

      /// Sets a new smaller count by destroying elements on the back.        
      /// Does nothing if 'desiredCount' is larger or equals the current.     
      ///   @attention never reallocates                                      
      ///   @param desiredCount the new count                                 
      template<CT::ContainsMany C> requires CT::IndexedLinearly<C>
      void Trim(this C& self, size_t desiredCount) noexcept;

      template<CT::ContainsMany C>
      void Optimize(this C&);

      /// Destroy all elements but don't deallocate memory unless we really   
      /// have to.                                                            
      ///   @attention will never reset state except disownment               
      ///   @attention will never reset type                                  
      template<CT::HeapAllocated C>
      void Clear(this C& self);

      template<CT::NotHeapAllocated C>
      void Clear(this C& self);

      /// Destroy all elements, deallocate memory and reset state and type.   
      ///   @attention notice that heap pointer is not zeroed here, as it     
      ///      is not a requirement. It is UB if you GetRaw while count is 0! 
      void Reset(this auto& self);

   protected:
      /// Erases an element at a specific index from a hash table             
      ///   @attention assumes that index points to a valid element           
      ///   @attention operates on all dimensions at once                     
      ///   @param h the handle to erase (intentionally by copy)              
      template<CT::ContainsMany C> requires CT::IndexedHashTable<C>
      void EraseFromTable(this C& self, CT::Handle auto h) assumptious;

      /// Erases an element at a specific index from a coverage table         
      ///   @attention assumes that index points to a valid element           
      ///   @attention operates on all dimensions at once                     
      ///   @param h the handle to erase                                      
      template<CT::ContainsMany C> requires CT::IndexedCoverage<C>
      void EraseFromTable(this C& self, CT::Handle auto const& h) assumptious;
   };

   #undef ThisCom
}
