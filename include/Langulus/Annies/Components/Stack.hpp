///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "../Container.hpp"


namespace Langulus::Annies::Component
{
   ///                                                                        
   /// Adds a variable to a container. Supports references.                   
   /// Increases the container's bytesize.                                    
   ///   @tparam T type of the variable (supports references)                 
   ///   @tparam ID the stack provider ID for use with other components.      
   ///      All stack/heap providers must have unique sequential IDs.         
   template<CT::NotVoid T, Cid ID>
   struct Stack {
      /// Refers back to this particular component instance through the       
      /// deduced 'this'. Just for convenience. It is #undef-ed at the end of 
      /// this file.                                                          
      #define ThisCom self.Stack<T, ID>

      using CTTI_Component = Yup;
      using CTTI_ReflectAs = void;
      using StackRequest   = T;
      using Id             = Values<ID>;
      using StackProvider  = Id;

      static constexpr int ComponentPrecedence = -2000;
      
      /// Dereference the first element inside the container                  
      constexpr decltype(auto) operator * (this auto&& self) assumptious {
         return ThisCom::GetStackInner();
      }

      /// Access the first element inside the container                       
      constexpr auto* operator -> (this auto&& self)
      requires (not ::std::is_void_v<DeptrAll<StackRequest>>) {
         ForEachIndirection(ThisCom::GetStackInner(), [](auto& i) {
            LglsAssert(i != nullptr, "Dereferencing nullptr");
         });
         return &DenseCast(ThisCom::GetStackInner());
      }

      /// Get a direct access to the stack memory                             
      template<Cid SID = ID>// requires (SID == ID)
      constexpr auto GetRaw(this auto&& self) noexcept {
         return &ThisCom::GetStackInner();
      }

      /// Get a direct access to the stack memory as a different type         
      template<class AS, Cid SID = ID, CT::Container C>// requires (SID == ID)
      constexpr auto GetRawAs(this C&& self) noexcept {
         using AScvq = LglsMutIf(C, AS*);
         return static_cast<AScvq>(ThisCom::GetRaw());
      }

      /// Get a direct access to the stack memory's end                       
      template<Cid SID = ID>
      constexpr auto GetRawEnd(this auto&& self) noexcept {
         return ThisCom::GetRaw() + 1;
      }

      /// Get a direct access to the stack memory's end                       
      template<Cid SID = ID>
      constexpr auto GetRawReserveEnd(this auto&& self) noexcept {
         return ThisCom::GetRawEnd();
      }

      /// Get a direct access to the stack memory                             
      template<Cid SID = ID>
      constexpr void* GetRawVoid(this auto&& self) noexcept {
         return const_cast<void*>(static_cast<const void*>(&ThisCom::GetStackInner()));
      }

      /// A safe way to get the first sparse entry after being resolved to    
      /// the most concrete type. Available only if container has DeepType.   
      ///   @return the most concrete representation of the first item        
      ///   @note defined in Handle.hpp because it requires HandleDisowned    
      template<Cid SID = ID, CT::Container C>
      auto GetResolved(this C&& self) -> RTTI::Block {
         RTTI::Block h {
            self.template GetRawVoid<SID>(),
            self.template GetType<SID>(),
            1
         };

         if constexpr (CT::Dense<T>)
            return h;
         else {
            auto& dense_item = DenseCast(self.Stack<T, ID>::Get());
            if constexpr (CT::Downcastable<Decay<T>>)
               return dense_item.Downcast();
            else
               return {&dense_item, MetaDataOf<Decay<T>>(), 1};
         }
      }

      /// Get the first contained element, removing 'count' indirections.     
      /// Available only if container has DeepType defined.                   
      ///   @attention throws if type is incomplete and origin was reached    
      ///   @tparam AS specify the type we wrap the result in.                
      ///      Using 'void' will choose C::DeepType.                          
      ///   @param self deduced this                                          
      ///   @param count how many levels of indirection to remove?            
      ///   @return the dense first element                                   
      ///   @note defined in Handle.hpp because it requires HandleDisowned    
      template<Cid SID = ID, CT::Container C>
      auto GetDense(this C&& self, size_t count = -1) -> RTTI::Block {
         RTTI::Block h {
            self.template GetRawVoid<SID>(),
            self.template GetType<SID>(),
            1
         };
         return h.GetDense(count); //TODO lacks statically-typed routine
      }

   protected:
      /// Get the heap pointer (inner)                                        
      template<Cid SID = ID>
      constexpr auto& GetStackInner(this auto&& self) noexcept {
         return self.template AccessStack<Stack>();
      }

      /// Set the heap pointer (inner)                                        
      template<Cid SID = ID>
      constexpr void SetStackInner(this auto& self, T&& data) noexcept {
         ThisCom::GetStackInner() = LglsFwd(data);
      }

      /// Default-initialize the variable                                     
      constexpr void ConstructDefault(this auto& self) noexcept requires CT::NotReference<T> {
         if constexpr (::std::is_trivially_default_constructible_v<T>)
            ThisCom::SetStackInner({});
      }

      /// MARK: ConstructFrom                                                 
      /// Transfer from any kind of container, respecting intents             
      ///   @param intent the intent and container to transfer from.          
      ///   @attention stack transfers only work if containers are binary     
      ///      compatible                                                     
      template<class C, CT::Intent I>
      void ConstructFrom(this C& self, I&& intent, size_t = 0) {
         auto src = intent->template GetRaw<ID>();
         auto dst = ThisCom::GetRaw();
         if constexpr(Same<decltype(dst), decltype(src)>) {
            IntentNew(dst, NestIntentOf(intent, *src));

            if constexpr (CT::Copied<I> or CT::Cloned<I>) {
               // This is needed because ownership components generally    
               // skip ConstructFrom with these intents.                   
               if_available(self.template EmplaceEntries<ID>(NestIntentOf(intent, *src)));
            }
                     
            decltype(auto) from = LglsFwd(intent.what);
            if constexpr (requires { from.template GetHashInner<ID>(); }) {
                  if_available(self.template SetHashInner<ID>(from.template GetHashInner<ID>()))
               else if_available(self.template ResetHash<ID>())
            }
         }
      }
   };

   #undef ThisCom
}
