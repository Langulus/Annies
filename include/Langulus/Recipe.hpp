///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "Many.hpp"
//#include "Text.hpp"
#include "Annies/Components/Multiprovider.hpp"
#include "Annies/Components/Stack.hpp"
#include "Annies/Components/Charged-Stack.hpp"


namespace Langulus::Annies::Inner
{
   /// Recipe extends the usual type-erased Many, by adding charge and        
         /// type as members.                                                       
   using RecipeBase = typename ManyBase::template Include<
      //Com::Stack<DMeta, 1>,         // Add the constructed type         //TODO consider using Com::Composite with Many on the stack, so we can take easy reference of the descriptor!
      Com::ChargedStack<>           // Add charge                       
   >;
}

namespace Langulus::Annies
{
   ///                                                                        
   ///   Recipe                                                               
   ///                                                                        
   ///   Used to contain creation instructions for any type. It is just a     
   /// type-erased Many - a descriptor - with a charge and a type.            
   /// Optimized for detecting small differences in descriptions.             
   /// For some context, these scripts mean the completely same thing:        
   ///    1) create*2(input(name("test")) output(Thing))                      
   ///    2) create*2 Thing(name("test"))      // memoized as Recipe          
   ///    3) create Thing*2(name("test"))      // memoized as Recipe          
   ///    4) create Thing*2("test")            // memoized as Recipe          
   ///    5) create Recipe*2(type(Thing), input(name("test")))                
   ///    6) create*2 Recipe(Thing, name("test"))                             
   ///    After execution all these are replaced by the two created Things    
   struct Recipe : Inner::RecipeBase {
   private:
      DMeta mTarget;

   public:
      using CTTI_ReflectAs = Recipe;
      using CTTI_Recipe    = Yup;
      using CTTI_Deep      = No;
      using Base           = Inner::RecipeBase;
      using DeepType       = Many;

      constexpr Recipe() noexcept {
         this->ConstructDefault();
      }
      constexpr Recipe(Recipe const& other)
         : mTarget {other.mTarget} {
         this->Absorb(Refer(other));
      }
      constexpr Recipe(Recipe&& other) noexcept 
         : mTarget {other.mTarget} {
         this->Absorb(Move(other));
         other.mTarget = {};
      }
      constexpr ~Recipe() noexcept {
         this->Destroy();
      }

      /// Create a recipe for a particular static target type                 
      ///   @tparam T what is the recipe for?                                 
      ///   @param arguments... arguments for the descriptor                  
      ///   @return the new recipe instance                                   
      template<class T>
      static Recipe For(auto&&...arguments) {
         Recipe result {LglsFwd(arguments)...};
         result.SetTarget(MetaDataOf<T>());
         return Abandon(result);
      }
   
      /// Same as above, but takes a type at runtime                          
      static Recipe Of(DMeta type, auto&&...arguments) {
         Recipe result {LglsFwd(arguments)...};
         result.SetTarget(type);
         return Abandon(result);
      }
   
   #if LANGULUS_FEATURE(MANAGED_REFLECTION)
      /// Same as above, but chooses target type from reflected token or
      /// unambiguous namespace-qualified suffix
      static Recipe Of(Token type, auto&&...arguments) {
         Recipe result {LglsFwd(arguments)...};
         result.SetTarget(RTTI::Registry::ResolveMetaDataToken(type));
         return Abandon(result);
      }
   #endif
   
      /// Same as above, but extracts target from the type of container       
      static Recipe Of(CT::Container auto const& typed, auto&&...arguments) {
         Recipe result {LglsFwd(arguments)...};
         result.SetTarget(typed.GetType());
         return Abandon(result);
      }

      /// Copy target and charge from another recipe                          
      ///   @param target_and_charge copy target type and charge from here    
      ///   @param arguments... arguments for the descriptor                  
      ///   @return the new recipe instance                                   
      static Recipe From(Recipe const& target_and_charge, auto&&...arguments) {
         Recipe result {LglsFwd(arguments)...};
         result.SetTarget(target_and_charge.GetTarget());
         result.SetCharge(target_and_charge.GetCharge());
         return Abandon(result);
      }

      /// Set what this recipe is for                                         
      template<class T>
      void SetTarget() noexcept {
         //*Com::Stack<DMeta, 1>::Get() = MetaDataOf<T>();
         //*Get<DMeta, 1>() = MetaDataOf<T>();
         mTarget = MetaDataOf<T>();
      }

      /// Set what this recipe is for                                         
      void SetTarget(DMeta type) noexcept {
         //*Com::Stack<DMeta, 1>::Get() = type;
         //*Get<DMeta, 1>() = type;
         mTarget = type;
      }

      /// What is this a recipe for?                                          
      DMeta GetTarget() const noexcept {
         //return *Com::Stack<DMeta, 1>::Get();
         return mTarget;//*Get<DMeta, 1>();
      }
   
      /// Get a shallow copy of the recipe descriptor                         
      Many GetDescriptor() const noexcept {
         return Many {Langulus::Absorb, *this};
      }
   
      /// Construction that either absorbs the provided containers, or        
      /// emplaces all A in the container                                     
      template<Disambiguate A1, class...AN>
      constexpr Recipe(A1&& a1, AN&&...an) {
         if constexpr (sizeof...(AN) == 0 and not CT::BoundedArray<A1>) {
            if constexpr (CT::DeepDense<Deint<A1>> or Same<Deint<A1>, Recipe>) {
               LglsAssumeUser(Same<Deint<A1>, Recipe>,
                  "Ambiguous use of construction "
                  "- you should use tag-dispatch with first argument either Absorb "
                  "(if you want to overwrite the container itself) or Piecewise "
                  "(if you want to overwrite the first item) in order to clearly "
                  "state your intent. Absorb will be used by default!"
               );
               this->Absorb(LglsFwd(a1));

               if constexpr (CT::Recipe<A1>) {
                  mTarget = DeintCast(a1).mTarget;
                  if constexpr (CT::Moved<A1>)
                     DeintCast(a1).mTarget = {};
               }
            }
            else this->EmplaceConstruct(LglsFwd(a1));
         }
         else {
            this->ConstructDefault();
            // A literal in a descriptor is one text argument, not N characters.
            auto argument = []<class A>(A&& value) -> decltype(auto) {
               if constexpr (CT::TextLiteral<A>)
                  return Text {LglsFwd(value)};
               else
                  return LglsFwd(value);
            };
            this->Insert(argument(LglsFwd(a1)), argument(LglsFwd(an))...);
         }
      }
      
      /// Construction that absorbs the provided containers                   
      template<class A1, class...AN>
      constexpr Recipe(Inner::Absorb, A1&& a1, AN&&...an) {
         if constexpr (sizeof...(AN) == 0) {
            this->Absorb(LglsFwd(a1));

            if constexpr (CT::Recipe<A1>) {
               mTarget = DeintCast(a1).mTarget;
               if constexpr (CT::Moved<A1>)
                  DeintCast(a1).mTarget = {};
            }
         }
         else {
            this->ConstructDefault();
            this->Concat(LglsFwd(a1), LglsFwd(an)...);
         }
      }
      
      /// Construction that emplaces all arguments inside                     
      template<class A1, class...AN>
      constexpr Recipe(Inner::Piecewise, A1&& a1, AN&&...an) {
         if constexpr (sizeof...(AN) == 0 and not CT::BoundedArray<A1>)
            this->EmplaceConstruct(LglsFwd(a1));
         else {
            this->ConstructDefault();
            this->Insert(LglsFwd(a1), LglsFwd(an)...);
         }
      }
      
      /// Assignment                                                          
      constexpr Recipe& operator = (Recipe const& other) {
         mTarget = other.mTarget;
         return this->AssignAbsorb(Refer(other));
      }
      constexpr Recipe& operator = (Recipe&& other) noexcept {
         mTarget = other.mTarget;
         other.mTarget = {};
         return this->AssignAbsorb(Move(other));
      }
      
      template<class A>
      constexpr Recipe& operator = (A&& argument) {
         if constexpr (CT::DeepDense<Deint<A>> or Same<Deint<A>, Recipe>) {
            LglsAssumeUser(Same<Deint<A>, Recipe>,
               "Ambiguous use of assignment "
               "- you should use either AssignAbsorb (if you want to overwrite "
               "the container itself) or Assign (if you want to overwrite the "
               "first item) in order to clearly state your intent. "
               "AssignAbsorb will be used by default!"
            );
            this->AssignAbsorb(LglsFwd(argument));

            if constexpr (CT::Recipe<A>) {
               mTarget = DeintCast(argument).mTarget;
               if constexpr (CT::Moved<A>)
                  DeintCast(argument).mTarget = {};
            }
            return *this;
         }
         else return this->Assign(LglsFwd(argument));
      }

      //using Com::Comparison<>::operator <=>;
      //using Com::Comparison<>::operator ==;

      //LANGULUS_API(ANNIES)
      //bool operator == (Recipe const& other) const noexcept;

      template<CT::Container C>// requires (not Same<C, Recipe>)
      constexpr bool operator == (C const& other) const noexcept {
         if constexpr (CT::Recipe<C>)
            return this->mTarget == other.mTarget and this->CompareEqual(other);
         else
            return this->CompareEqual(other);
      }
   };
}

#if defined(LANGULUS_EXPORT_ALL) or defined(LANGULUS_EXPORT_ANNIES)
namespace Langulus::Annies::Component
{
   extern template void  Inner::RecipeBase::ConstructDefault<Recipe>(this Recipe&& self) noexcept;
   extern template void  Inner::RecipeBase::Absorb<Recipe, Recipe>(this Recipe& self, Recipe&& from);
   extern template void  Inner::RecipeBase::Destroy<Recipe>(this Recipe& self);
   extern template void  Inner::RecipeBase::Free<true, Recipe>(this Recipe& self);
   extern template void  Inner::RecipeBase::Free<false, Recipe>(this Recipe& self);
   extern template void  Inner::RecipeBase::Keep<Recipe>(this Recipe& self);
   extern template Recipe& Inner::RecipeBase::AssignAbsorb<Recipe, Recipe>(this Recipe& self, Recipe&& rhs);
   extern template bool  Inner::RecipeBase::IsMissingDeep<Recipe>(this Recipe const& self) noexcept;
}
#else
namespace Langulus::Annies::Component
{
   template LANGULUS_IMPORT() void  Inner::RecipeBase::ConstructDefault<Recipe>(this Recipe&& self) noexcept;
   template LANGULUS_IMPORT() void  Inner::RecipeBase::Absorb<Recipe, Recipe>(this Recipe& self, Recipe&& from);
   template LANGULUS_IMPORT() void  Inner::RecipeBase::Destroy<Recipe>(this Recipe& self);
   template LANGULUS_IMPORT() void  Inner::RecipeBase::Free<true, Recipe>(this Recipe& self);
   template LANGULUS_IMPORT() void  Inner::RecipeBase::Free<false, Recipe>(this Recipe& self);
   template LANGULUS_IMPORT() void  Inner::RecipeBase::Keep<Recipe>(this Recipe& self);
   template LANGULUS_IMPORT() Recipe& Inner::RecipeBase::AssignAbsorb<Recipe, Recipe>(this Recipe& self, Recipe&& rhs);
   template LANGULUS_IMPORT() bool  Inner::RecipeBase::IsMissingDeep<Recipe>(this Recipe const& self) noexcept;
}
#endif

#ifdef LANGULUS_TEXT_INCLUDED
namespace Langulus::CTTI
{
   /// Rule for serializing Recipe to Text                                    
   template<>
   struct SerializationRule<Annies::Text, Annies::Recipe> {
      using S = Serializer<Annies::Text>;
      using Context = typename S::Context;

      static void Serialize(Annies::Recipe const& recipe, Annies::Text& out, Context* context) {
         // What is this a recipe for?                                  
         out += recipe.GetTarget().GetShortestUnambiguousToken();
         out += recipe.GetCharge();

         // Serialize the descriptor                                    
         auto argument = recipe.GetDescriptor();
         out += Serial::OpenScope.Token;
         Langulus::Serialize(argument, out, context);
         out += Serial::CloseScope.Token;
      }
   };
}
#endif