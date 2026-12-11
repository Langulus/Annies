///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "Many.hpp"
#include "Annies/Components/Tagged-Stack.hpp"


namespace Langulus::Annies::Inner
{
   /// Tags extend the usual type-erased Many, by adding tag member.          
   template<class TAG>
   using TTagBase = typename ManyBase::template Include<//TODO consider using Com::Composite with Many on the stack, so we can take easy reference of the data!
      Com::TaggedStack<TMeta, TAG>  // Add tag                          
   >;
}

namespace Langulus::Annies
{
   /// MARK: TTag                                                             
   ///                                                                        
   /// A statically-tagged or dynamically tagged Many container.              
   template<class TAG> 
   struct TTag : Inner::TTagBase<TAG> {
      using CTTI_ReflectAs = Tag;
      using CTTI_Tag       = Yup;
      using CTTI_Deep      = No;
      using Base           = Inner::TTagBase<TAG>;

      constexpr TTag() noexcept {
         this->ConstructDefault();
      }
      constexpr TTag(TTag const& other) {
         this->Absorb(Refer(other));
      }
      constexpr TTag(TTag&& other) noexcept  {
         this->Absorb(Move(other));
      }
      constexpr ~TTag() noexcept {
         this->Destroy();
      }

      /// Construction that either absorbs the provided containers, or        
      /// emplaces all A in the container                                     
      template<Disambiguate A1, class...AN>
      constexpr TTag(A1&& a1, AN&&...an) {
         if constexpr (sizeof...(AN) == 0 and not CT::BoundedArray<A1>) {
            if constexpr ((CT::DeepDense<A1> and not CT::Handle<A1>) or CT::Tag<A1>) {
               LglsAssumeUser(::std::is_void_v<TAG> or SameAsOneOf<Deint<A1>, TTag, Tag, TAG>,
                  "Ambiguous use of construction "
                  "- you should use tag-dispatch with first argument either Absorb "
                  "(if you want to overwrite the container itself) or Piecewise "
                  "(if you want to overwrite the first item) in order to clearly "
                  "state your intent. Absorb will be used by default!"
               );
               this->Absorb(LglsFwd(a1));
            }
            else {
               this->ConstructDefault();
               this->EmplaceConstruct(LglsFwd(a1));
            }
         }
         else {
            this->ConstructDefault();
            this->Insert(LglsFwd(a1), LglsFwd(an)...);
         }
      }
      
      /// Construction that absorbs the provided containers                   
      template<class A1, class...AN>
      constexpr TTag(Inner::Absorb, A1&& a1, AN&&...an) {
         if constexpr (sizeof...(AN) == 0)
            this->Absorb(LglsFwd(a1));
         else {
            this->ConstructDefault();
            this->Concat(LglsFwd(a1), LglsFwd(an)...);
         }
      }
      
      /// Construction that emplaces all arguments inside                     
      template<class A1, class...AN>
      constexpr TTag(Inner::Piecewise, A1&& a1, AN&&...an) {
         this->ConstructDefault();
         
         if constexpr (sizeof...(AN) == 0 and not CT::BoundedArray<A1>)
            this->EmplaceConstruct(LglsFwd(a1));
         else
            this->Insert(LglsFwd(a1), LglsFwd(an)...);
      }
      
      /// Create an empty tag from a dynamic tag, type and state              
      ///   @param tag type of the tag                                        
      ///   @param type type of the contained data                            
      ///   @param states optional states of the container                    
      ///   @return the new tag instance                                      
      static TTag Typed(TMeta tag, DMeta type = {}, int states = 0) requires ::std::is_void_v<TAG> {
         TTag result;
         result.SetTag(tag);
         result.SetType(type);
         result.SetState(states);
         return result;
      }

      /// Same as above, but copies the tag from another TTag                 
      static TTag Typed(CT::Tag auto const& source, DMeta type = {}, int states = 0) requires ::std::is_void_v<TAG> {
         TTag result;
         result.SetTag(source.GetTag());
         result.SetType(type);
         result.SetState(states);
         return result;
      }

      /// Create a tag by manually specifying the tag ID                      
      static TTag From(TMeta tag, auto&&...arguments) requires ::std::is_void_v<TAG> {
         TTag result {LglsFwd(arguments)...};
         result.SetTag(tag);
         return result;
      }

      /// Create a tag by extracting tag ID from another container            
      static TTag From(CT::Tag auto const& source, auto&&...arguments) requires ::std::is_void_v<TAG> {
         return From(source.GetTag(), LglsFwd(arguments)...);
      }

      /// Assignment                                                          
      constexpr TTag& operator = (TTag const& other) {
         return this->AssignAbsorb(Refer(other));
      }
      constexpr TTag& operator = (TTag&& other) noexcept {
         return this->AssignAbsorb(Move(other));
      }
      
      template<class A>
      constexpr TTag& operator = (A&& argument) {
         if constexpr ((CT::DeepDense<A> and not CT::Handle<A>) or CT::Tag<A>) {
            LglsAssumeUser(::std::is_void_v<TAG> or SameAsOneOf<Deint<A>, TTag, Tag, TAG>,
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

      /// MARK: Compare                                                       
      /// Compare tags for equality                                           
      ///   @param rhs the tag to compare against                             
      ///   @return true if tags match                                        
      template<CT::NoIntent RHS>
      constexpr bool operator == (RHS const& rhs) const {
         if constexpr (CT::Tag<RHS>) {
            return this->GetTag() == rhs.GetTag()
               and GetData() == rhs.GetData();
         }
         else return GetData() == rhs;
      }

      /// Three-way comparison of tags                                        
      ///   @param rhs the tag to compare against                             
      ///   @returns the ordering                                             
      template<CT::NoIntent RHS>
      constexpr auto operator <=> (RHS const& rhs) const noexcept {
         if constexpr (CT::Tag<RHS>)
            return GetData() <=> rhs.GetData();
         else
            return GetData() <=> rhs;
      }

      /// Get the data part of the tag                                        
      Many GetData() const {
         return Many {Langulus::Absorb, *this};
      }
   };
}

#if defined(LANGULUS_EXPORT_ALL) or defined(LANGULUS_EXPORT_ANNIES)
namespace Langulus::Annies::Component
{
   extern template void  Inner::TTagBase<void>::ConstructDefault<Tag>(this Tag&& self) noexcept;
   extern template void  Inner::TTagBase<void>::Absorb<Tag, Tag>(this Tag& self, Tag&& from);
   extern template void  Inner::TTagBase<void>::Destroy<Tag>(this Tag& self);
   extern template void  Inner::TTagBase<void>::Free<true, Tag>(this Tag& self);
   extern template void  Inner::TTagBase<void>::Free<false, Tag>(this Tag& self);
   extern template void  Inner::TTagBase<void>::Keep<Tag>(this Tag& self);
   extern template Tag&  Inner::TTagBase<void>::AssignAbsorb<Tag, Tag>(this Tag& self, Tag&& rhs);
   extern template bool  Inner::TTagBase<void>::IsMissingDeep<Tag>(this Tag const& self) noexcept;
}
#else
namespace Langulus::Annies::Component
{
   template LANGULUS_IMPORT() void  Inner::TTagBase<void>::ConstructDefault<Tag>(this Tag&& self) noexcept;
   template LANGULUS_IMPORT() void  Inner::TTagBase<void>::Absorb<Tag, Tag>(this Tag& self, Tag&& from);
   template LANGULUS_IMPORT() void  Inner::TTagBase<void>::Destroy<Tag>(this Tag& self);
   template LANGULUS_IMPORT() void  Inner::TTagBase<void>::Free<true, Tag>(this Tag& self);
   template LANGULUS_IMPORT() void  Inner::TTagBase<void>::Free<false, Tag>(this Tag& self);
   template LANGULUS_IMPORT() void  Inner::TTagBase<void>::Keep<Tag>(this Tag& self);
   template LANGULUS_IMPORT() Tag&  Inner::TTagBase<void>::AssignAbsorb<Tag, Tag>(this Tag& self, Tag&& rhs);
   template LANGULUS_IMPORT() bool  Inner::TTagBase<void>::IsMissingDeep<Tag>(this Tag const& self) noexcept;
}
#endif

/// Define a tag                                                              
///   @param T the tag, as it appears in namespace Langulus::Tags             
///   @param INFOSTRING information about the tag's purpose                   
#define LANGULUS_DEFINE_TAG(T, INFOSTRING, ...) \
   namespace Langulus::Tags { struct T; } \
   namespace Langulus::CTTI { template<> struct DefineTag<::Langulus::Tags::T> : NamedTag<#T> {}; } \
   namespace Langulus::Tags { \
      struct T : Annies::TTag<T> { \
         using CTTI_Info = Yes<INFOSTRING>; \
         using Annies::TTag<T>::TTag; \
         using Annies::TTag<T>::operator =; \
         __VA_ARGS__; \
         template<class D> static T Typed(int states = 0) { \
            T result; \
            result.SetType(MetaDataOf<D>()); \
            result.SetState(states); \
            return result; \
         } \
         template<class...ST, CT::Text...TT> \
         static T Past(TT&&...tokens) { \
            return T {Langulus::Absorb, Many::Past<ST...>(LglsFwd(tokens)...)}; \
         } \
         template<class...ST, CT::Text...TT> \
         static T Future(TT&&...tokens) { \
            return T {Langulus::Absorb, Many::Future<ST...>(LglsFwd(tokens)...)}; \
         } \
      }; \
   }

#ifdef LANGULUS_TEXT_INCLUDED
namespace Langulus::CTTI
{
   /// Rule for serializing tags to Text.                                     
   template<CT::Tag T>
   struct SerializationRule<Annies::Text, T> {
      using S = Serializer<Annies::Text>;
      using Context = typename S::Context;

      static void Serialize(T const& tag, Annies::Text& out, Context* context) {
         // Tag name                                                    
         out += tag.GetTag().GetName();

         // Serialize the data                                          
         auto argument = tag.GetData();
         out += Serial::OpenScope.Token;
         Langulus::Serialize(argument, out, context);
         out += Serial::CloseScope.Token;
      }
   };
}
#endif