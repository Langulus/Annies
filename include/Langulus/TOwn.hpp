///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "Annies/Container.hpp"
#include "Annies/Components/State-Stack.hpp"
#include "Annies/Components/Typed-Static.hpp"
#include "Annies/Components/Stack.hpp"
#include "Annies/Components/Count-Static.hpp"
#include "Annies/Components/Deepening.hpp"
#include "Annies/Components/Emplacement.hpp"
#include "Annies/Components/Assignment.hpp"
#include "Annies/Components/Comparison.hpp"
#include <Langulus/CT/Number.hpp>
#include <utility>


namespace Langulus::Annies::Inner
{
   template<CT::NotVoid T> requires CT::NotReference<T>
   using TOwnBase = Com::Container<
      Com::StateStack<>,                  // Force stateless            
      Com::TypedStatic<DMeta, T>,         // Statically typed           
      Com::Stack<T>,                      // Element on the stack       
      Com::CountStatic<1u>,               // Statically sized           
      Com::Deepening<Many>,               // Makes container deep       
      Com::Emplacement<>,                 // Can be emplaced            
      Com::Assignment<>,                  // Can be reassigned          
      Com::Comparison<>                   // Can be compared            
   >;
}

namespace Langulus::Annies
{
   ///                                                                        
   /// A statically typed stack-based container of size 1.                    
   /// You can optionally add tags to it. Can be used in unions.              
   /// Default construction value-initializes the slot. Moving resets the
   /// source to T{}. The wrapper never releases an external resource.
   ///   @attention doesn't hold any other data, so it is safe to avoid       
   ///      reflecting it as anything beyond the inner type altogether. The   
   ///      TOwn is simply invisible to the reflection system.                
   template<CT::NotVoid T, class...TAGS>
   struct TOwn : Inner::TOwnBase<T> {
   private:
      static constexpr bool Resettable = ::std::is_default_constructible_v<T>
         and ::std::is_move_assignable_v<T>;
      static constexpr bool Movable = Resettable and ::std::is_move_constructible_v<T>;
      static constexpr bool NothrowReset = ::std::is_nothrow_default_constructible_v<T>
         and ::std::is_nothrow_move_assignable_v<T>;

   public:
      using CTTI_ReflectAs = T; 
      using CTTI_Tagged    = Types<TAGS...>;
      using CTTI_POD       = No;
      using Base           = Inner::TOwnBase<T>;

      // Can be seamlessly used as a scalar operand by Langulus::Math   
      using CTTI_Number       = Maybe<CT::Number<T>>;
      using CTTI_CustomNumber = Maybe<CT::Number<T>>;

      constexpr TOwn() noexcept(::std::is_nothrow_default_constructible_v<T>
         and ::std::is_nothrow_move_constructible_v<T>)
      requires (::std::is_default_constructible_v<T> and ::std::is_move_constructible_v<T>)
         : Base {Stackwise, T {}} {}

      constexpr TOwn(TOwn const&) = default;
      constexpr TOwn& operator = (TOwn const&) = default;

      constexpr TOwn(TOwn&& other) noexcept(NothrowReset and ::std::is_nothrow_move_constructible_v<T>)
      requires Movable
         : Base {Stackwise, ::std::exchange(other.GetValue(), T {})} {}

      constexpr TOwn(TOwn&&) requires (not Movable) = delete;

      constexpr TOwn& operator = (TOwn&& other) noexcept(NothrowReset and ::std::is_nothrow_move_constructible_v<T>)
      requires Movable {
         if (this != &other)
            GetValue() = ::std::exchange(other.GetValue(), T {});
         return *this;
      }

      constexpr TOwn& operator = (TOwn&&) requires (not Movable) = delete;

      constexpr  TOwn(T const& source)
         : Base {Stackwise, source} {}

      constexpr  TOwn(T&& source) noexcept(::std::is_nothrow_move_constructible_v<T>)
         : Base {Stackwise, LglsFwd(source)} {}

      constexpr ~TOwn() noexcept = default;

      constexpr auto GetValue() & noexcept -> T& {
         return this->GetStackInner();
      }

      constexpr auto GetValue() const& noexcept -> T const& {
         // Constness applies to the slot, not to a stored pointer's pointee.
         return const_cast<T const&>(this->GetStackInner());
      }

      constexpr void Reset() noexcept(NothrowReset)
      requires Resettable {
         GetValue() = T {};
      }

      /// Three-way comparison                                                
      constexpr auto operator <=> (const TOwn& rhs) const noexcept {
         return Base::GetStackInner() <=> rhs.GetStackInner();
      }

      friend constexpr auto operator <=> (const TOwn& lhs, T const& rhs) noexcept {
         return lhs.GetStackInner() <=> rhs;
      }

      friend constexpr auto operator <=> (T const& lhs, const TOwn& rhs) noexcept {
         return lhs <=> rhs.GetStackInner();
      }

      /// Equality comparison                                                 
      constexpr bool operator == (const TOwn& rhs) const noexcept {
         return Base::GetStackInner() == rhs.GetStackInner();
      }

      friend constexpr bool operator == (const TOwn& lhs, T const& rhs) noexcept {
         return lhs.GetStackInner() == rhs;
      }

      friend constexpr bool operator == (T const& lhs, const TOwn& rhs) noexcept {
         return lhs == rhs.GetStackInner();
      }

      explicit constexpr operator bool() const {
         return static_cast<bool>(GetValue());
      }

      /// Implicitly casts to the contained type                              
      constexpr operator T& () noexcept {
         return GetValue();
      }
      constexpr operator T const& () const noexcept {
         return GetValue();
      }
   };
}