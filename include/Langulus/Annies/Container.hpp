///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "Component.hpp"
#include "Components/State-Stack.hpp"
#include <Langulus/IntentOf.hpp>
#include <Langulus/MetaOf.hpp>
#include <Langulus/Utils/Sequence.hpp>
#include <Langulus/HashOf.hpp>
#include <Langulus/CT/Bool.hpp>
#include <Langulus/CT/Deep.hpp>
#include <Langulus/CT/NullTerminated.hpp>
#include <concepts>
#include <memory>


namespace Langulus::Annies
{
   /// MARK: Predeclarations                                                  
   namespace Component
   {
      template<CT::Component...C> requires ValidComponentOrder<C...>
      struct LANGULUS_EBCO Container;
   }

   namespace Inner
   {
      struct DisambiguatorTag {
         using CTTI_Void          = void;
         using CTTI_ReflectAs     = void;
         using CTTI_Disambiguator = Yup;
      };

      /// Tag for calling container constructors that initalize the           
      /// internal stack tuple. Extensively used by handles and iterators.    
      struct Stackwise : DisambiguatorTag {};

      /// Tag for calling container constructors that emplace elements.       
      /// Often used to disambiguate and state clear intent.                  
      struct Piecewise : DisambiguatorTag {};

      /// Tag for calling container constructors that absorb container.       
      /// Often used to disambiguate and state clear intent.                  
      struct Absorb : DisambiguatorTag {};

      /// Tag for calling container constructors that slice containers.       
      /// Often used to disambiguate and state clear intent.                  
      template<Cid>
      struct Slice : DisambiguatorTag {};

      /// Share suffix traversals between containers with common components.
      template<class PICK>
      constexpr No GetStackOffsetInner(size_t&, Types<>) noexcept {
         return {};
      }

      template<class PICK, class C, class... REST>
      constexpr auto GetStackOffsetInner(size_t& offset, Types<C, REST...>) noexcept {
         if constexpr (requires { typename C::Subcomponents; }) {
            using Result = decltype(GetStackOffsetInner<PICK>(offset, typename C::Subcomponents{}));
            if constexpr (::std::same_as<Result, No>) {
               GetStackOffsetInner<PICK>(offset, typename C::Subcomponents{});
               return GetStackOffsetInner<PICK>(offset, Types<REST...>{});
            }
            else
               return GetStackOffsetInner<PICK>(offset, typename C::Subcomponents{});
         }
         else if constexpr (CT::DerivedFrom<C, PICK>)
            return true;
         else {
            if constexpr (requires { typename C::StackRequest; }) {
               if constexpr (CT::NotVoid<typename C::StackRequest>)
                  ++offset;
            }
            return GetStackOffsetInner<PICK>(offset, Types<REST...>{});
         }
      }

      template<class PICK, Cid SID>
      constexpr No GetHeapFooterOffsetInner(
         size_t, size_t, size_t&, Types<>
      ) noexcept {
         return {};
      }

      template<class PICK, Cid SID, class C, class... REST>
      constexpr auto GetHeapFooterOffsetInner(
         size_t const count, size_t const indirects, size_t& offset,
         Types<C, REST...>
      ) noexcept {
         if constexpr (requires { typename C::Subcomponents; }) {
            using Result = decltype(GetHeapFooterOffsetInner<PICK, SID>(
               count, indirects, offset, typename C::Subcomponents{}));
            if constexpr (::std::same_as<Result, No>) {
               GetHeapFooterOffsetInner<PICK, SID>(
                  count, indirects, offset, typename C::Subcomponents{});
               return GetHeapFooterOffsetInner<PICK, SID>(
                  count, indirects, offset, Types<REST...>{});
            }
            else
               return GetHeapFooterOffsetInner<PICK, SID>(
                  count, indirects, offset, typename C::Subcomponents{});
         }
         else if constexpr (CT::DerivedFrom<C, PICK>)
            return true;
         else {
            if constexpr (requires { typename C::HeapRequest; }) {
               using R = typename C::HeapRequest;
               if constexpr (Component::IsLocalFooterRequest<R> and C::Id::template Contains<SID>) {
                  offset += sizeof(TypeOf<R>)
                     * (R::AllocatedPerElement ? count / R::AllocatedPerElement : 1)
                     * (R::AllocatedPerIndirection ? indirects : 1);
               }
            }
            return GetHeapFooterOffsetInner<PICK, SID>(
               count, indirects, offset, Types<REST...>{});
         }
      }

      /// MARK: DecideHandleType                                              
      /// Inner function that picks the best possible handle type, depending  
      /// on a container's constness and type-erasedness, as well as member   
      /// types HandleType and HandleMutType. Guarantees to always result in  
      /// a handle. No-op if C is already a handle.                           
      ///   @attention multidimensional containers should result in multi-    
      ///      dimensional handles                                            
      template<CT::Container C> 
      consteval auto DecideHandleType() {
         static_assert(not CT::Sheddable<C>, "Strip sheddables first");
         static_assert(not CT::Reference<C>, "Strip references first");

         if constexpr (CT::Handle<C>) {
            // No-op                                                    
            return Types<C> {};
         }
         else if constexpr (requires {typename C::HandleType; typename C::HandleMutType; }) {
            // Always prioritize custom handle types if defined         
            using mutbl = typename C::HandleMutType;
            using immut = typename C::HandleType;
            static_assert(CT::Multidimensional<C> == CT::Multidimensional<mutbl>, 
               "Handle must be of same dimensionality"
            );
            static_assert(CT::Multidimensional<C> == CT::Multidimensional<immut>, 
               "Handle must be of same dimensionality"
            );

            if constexpr (CT::Multidimensional<C>) {
               static_assert(C::Dimensions::Count == mutbl::Dimensions::Count, 
                  "Custom HandleMutType doesn't represent container dimensions properly!"
               );
               static_assert(C::Dimensions::Count == immut::Dimensions::Count, 
                  "Custom HandleType doesn't represent container dimensions properly!"
               );
            }

            return Types<Tmut<C, mutbl, immut>> {};
         }
         else if_constexpr_type_erased(C) {
            // Type-erased handle                                       
            static_assert(not CT::Multidimensional<C>, 
               "Multidimensional containers should result in multidimensional handles! "
               "Define HandleMutType and HandleType!"
            );

            if constexpr (CT::Owned<C>)
               return Types<Tmut<C, HandleMut,         Handle>> {};
            else
               return Types<Tmut<C, HandleDisownedMut, HandleDisowned>> {};
         }
         #if not LANGULUS(FORCE_TYPE_ERASURE)
         else {
            // Statically-typed handle                                  
            static_assert(not CT::Multidimensional<C>, 
               "Multidimensional containers should result in multidimensional handles! "
               "Define HandleMutType and HandleType!"
            );

            using T     = TypeOf<C>;
            using Inner = LglsMutIf(C, T&);
            if constexpr (CT::Owned<C>)
               return Types<THandle        <Inner>> {};
            else
               return Types<THandleDisowned<Inner>> {};
         }
         #endif
      }

      /// MARK: DecidePickType                                                
      /// Inner function that picks the best possible handle or reference     
      /// type, depending on a container's constness and type-erasedness, as  
      /// well as member types HandleType and HandleMutType. Unlike           
      /// DecideHandleType, this one will prefer to use references whenever   
      /// possible.                                                           
      template<CT::Container C> 
      consteval auto DecidePickType() {
         static_assert(not CT::Sheddable<C>, "Strip sheddables first");
         static_assert(not CT::Reference<C>, "Strip references first");

         if constexpr (requires {typename C::Pick; typename C::PickMut; }) {
            // Always prioritize custom pick types if defined           
            return Types<Tmut<C, typename C::PickMut, typename C::Pick>> {};
         }
         else if_constexpr_type_erased(C) {
            // Type-erased containers always result in handle picks     
            return DecideHandleType<C>();
         }
         #if not LANGULUS(FORCE_TYPE_ERASURE)
         else {
            // Statically-typed container - always prefer a reference,  
            // unless we're referencing an owned pointer                
            using T = TypeOf<C>;
            if constexpr (CT::Owned<C> and CT::Sparse<T> and CT::Mutable<C>)
               return DecideHandleType<C>();
            else
               return Types<LglsMutIf(C, T&)> {};
         }
         #endif
      }

      /// Either integrate in an already existing multi-, or create           
      /// one to incorporate similar components.                              
      template<class OLD, class NEW>
      consteval auto CoalesceComponentsIntegrate() {
         static_assert(OLD::ComponentPrecedence == NEW::ComponentPrecedence);
         if constexpr (requires { typename OLD::Subcomponents; }) {
            // Integrate inside a multitype/multiprovider/multiowner    
            // of the same precedence                                   
            return Types<typename OLD::template Include<NEW>>{};
         }
         else {
            // Matching precedence - NEW has to be integrated           
            static_assert(not Same<OLD, NEW>,
               "Duplicated component");
            static_assert(OLD::Id::template Intersect<typename NEW::Id>::Empty,
               "Overlapping ids");
            
            // If both components are providers, combine them into a    
            // multiprovider                                            
            //TODO do the same for multitype and multiown               
            if constexpr ((requires { typename OLD::StackProvider; } or requires { typename OLD::HeapProvider; })
            and           (requires { typename NEW::StackProvider; } or requires { typename NEW::HeapProvider; })) {
               return Types<Com::Multiprovider<OLD, NEW>>{};
            }
            else return Types<OLD, NEW>{};
         }
      }

      /// MARK: CoalesceComponents                                            
      template<class NEW1, class OLD1, class OLD2, class...OLDN>
      consteval auto CoalesceComponentsInnerInner() {
         if constexpr (NEW1::ComponentPrecedence < OLD1::ComponentPrecedence)
            return Types<NEW1, OLD1, OLD2, OLDN...> {};
         else if constexpr (NEW1::ComponentPrecedence == OLD1::ComponentPrecedence)
            return CoalesceComponentsIntegrate<OLD1, NEW1>() + Types<OLD2, OLDN...>{};
         else if constexpr (NEW1::ComponentPrecedence < OLD2::ComponentPrecedence)
            return Types<OLD1, NEW1, OLD2, OLDN...> {};
         else if constexpr (NEW1::ComponentPrecedence == OLD2::ComponentPrecedence)
            return Types<OLD1>{} + CoalesceComponentsIntegrate<OLD2, NEW1>() + Types<OLDN...>{};
         else
            return Types<OLD1, OLD2>{} + CoalesceComponentsInnerInner<NEW1, OLDN...>();
      }

      /// MARK: CoalesceComponents                                            
      template<class OLD, class NEW1, class...NEWN>
      consteval auto CoalesceComponentsInner() {
         auto result = Expand(OLD{}, []<class...O> {
            if constexpr (sizeof...(O) == 1) {
               if constexpr (((NEW1::ComponentPrecedence < O::ComponentPrecedence) and ...))
                  return Types<NEW1, O...> {};
               else if constexpr (((NEW1::ComponentPrecedence == O::ComponentPrecedence) and ...))
                  return CoalesceComponentsIntegrate<O..., NEW1>();
               else
                  return Types<O..., NEW1>{};
            }
            else return CoalesceComponentsInnerInner<NEW1, O...>();
         });

         if constexpr (sizeof...(NEWN) == 0)
            return result;
         else
            return CoalesceComponentsInner<decltype(result), NEWN...>();
      }

      /// Inserts new components at the proper place, considering precedence  
      /// and Ids. Produces a new Container<OLD + NEW>.                       
      template<CT::Typelist OLD, CT::Component...NEW>
      consteval auto CoalesceComponents() {
         return Expand(CoalesceComponentsInner<OLD, NEW...>(), []<class...C> {
            return ::std::type_identity<Component::Container<C...>> {};
         });
      }
   }

   
   template<CT::Container C>
   using DecideHandle = typename decltype(Inner::DecideHandleType<Deref<C>>())::First;

   template<CT::Container C>
   using DecidePick = typename decltype(Inner::DecidePickType<Deref<C>>())::First;

   template<class...T>
   concept Disambiguate = ((not Same<T, Describe>
       and not requires { typename Decay<T>::CTTI_Disambiguator; }
     ) and ...);
}

namespace Langulus
{
   constexpr Annies::Inner::Stackwise Stackwise {};
   constexpr Annies::Inner::Piecewise Piecewise {};
   constexpr Annies::Inner::Absorb    Absorb {};
   template<Annies::Cid ID>
   constexpr Annies::Inner::Slice<ID> Slice {};
}

namespace Langulus::Annies::Component
{
   template<class L>
   using MakeCompactTuple = typename decltype(Expand(L{}, []<class...T> {
      return ::std::type_identity<CompactTuple<T...>>{};
   }))::type;

   /// MARK: Container                                                        
   ///                                                                        
   /// A container definition using composition                               
   ///   @tparam COMPONENTS list of components that define the container      
   ///      behavior. Order is verified based on ComponentPrecedence members  
   ///      for various reasons, the main ones being initialization order and 
   ///      build-time optimization: too many superficially different template
   ///      specializations will bloat code generation significantly and slow 
   ///      builds down a lot...                                              
   template<CT::Component...COMPONENTS> requires ValidComponentOrder<COMPONENTS...>
   struct LANGULUS_EBCO Container : DecideStateComponent<COMPONENTS...>, COMPONENTS... {
      using CTTI_Container = Yup;
      using CTTI_POD       = No;
      using StateComponent = DecideStateComponent<COMPONENTS...>;
      using ComponentList  = Types<StateComponent, COMPONENTS...>;
      using Base           = Container;

      /// Generate a new container type with additional components            
      template<CT::Component...MORE>
      using Include = typename decltype(Annies::Inner::CoalesceComponents<Types<COMPONENTS...>, MORE...>())::type;

      /// Get the number of heap providers (all dimensions)                   
      /// Needs to be public, because it's used in concept checks.            
      template<CT::Typelist L = ComponentList>
      static consteval size_t CountHeapProviders() {
         size_t count = 0;
         ForEach(L{}, [&count]<class C> {
            if constexpr (requires { typename C::Subcomponents; })
               count += CountHeapProviders<typename C::Subcomponents>();
            else if constexpr (requires { typename C::HeapProvider; })
               ++count;
         });
         return count;
      }

      // Here lies the stack. It is an optimized tuple that is filled   
      // with StackRequest(s) from components.                          
      /// @attention needs to be public, so that containers can be used 
      /// in unions!                                                    
      MakeCompactTuple<decltype(Inner::DefineStack(ComponentList{}))> mStack;

      static consteval auto GetDimensions() {
         //WORKAROUND lambda required due to GCC bug                    
         return []<class C> {
            if constexpr (requires { typename C::Dimensions; })
               return typename C::Dimensions {};
            else
               return Values<0> {};
         }.template operator()<Container>();
      }
      
   protected:
      template<CT::Component...C> requires ValidComponentOrder<C...>
      friend struct Container;

      LglsComStateStack(friend);
      LglsComTypedStack(friend);
      LglsComVerbedStack(friend);
      LglsComTaggedStack(friend);
      LglsComStack(friend);
      LglsComHeapReference(friend);
      LglsComHeapMovable(friend);
      LglsComHeapImmovable(friend);
      LglsComOwnershipEmergent(friend);
      LglsComOwnershipStack(friend);
      LglsComCountHeap(friend);
      LglsComCountStack(friend);
      LglsComCountStatic(friend);
      LglsComReserveStack(friend);
      LglsComOwnershipDeepHeap(friend);
      LglsComOwnershipDeepReference(friend);
      LglsComOwnershipDeepEmergent(friend);
      LglsComOwnershipDeepStack(friend);
      LglsComHashStack(friend);
      LglsComHashHeap(friend);
      LglsComHashEmergent(friend);
      LglsComDictionaryHeap(friend);
      LglsComComparison(friend);
      LglsComEmplacement(friend);
      LglsComAssignment(friend);
      LglsComInsertion(friend);
      LglsComMerging(friend);
      LglsComConversion(friend);
      LglsComReserveEmergent(friend);
      LglsComIndexedHashHeap(friend);
      LglsComIndexedHashStack(friend);
      LglsComIndexedCoverageStack(friend);
      LglsComIndexedComposite(friend);
      LglsComIndexedCommon(friend);
      LglsComIndexedCommonHashed(friend);
      LglsComIndexedLinear(friend);
      LglsComRemoval(friend);
      LglsComIterationOperators(friend);
      LglsComChargedStack(friend);
      LglsComDescriptor(friend);
      LglsComDeepening(friend);
      LglsComIterationForEach(friend);
      LglsComIterationRange(friend);
      LglsComIterationOperators(friend);

      /// Default constructor doesn't initialize anything.                    
      /// Your container needs to call ConstructDefault manually.             
      constexpr Container() noexcept = default;

      /// A tag-dispatch constructor that forwards arguments to mStack.       
      /// Used in some niche container cases, like TOwn.                      
      constexpr Container(Inner::Stackwise, auto&&...arguments)
         : mStack {LglsFwd(arguments)...} {}

      /// Default destructor does nothing. Each container has to implement    
      /// it, most likely by calling this->Destroy(). This is needed, because 
      /// the destructor relies on properly deducing 'this'.                  
      constexpr ~Container() noexcept = default;
      
      /// MARK: CountHeapRequests                                             
      /// Get the total number of heap requests (all dimensions)              
      template<CT::Typelist L = ComponentList>
      static consteval size_t CountHeapRequests() {
         size_t count = 0;
         ForEach(L{}, [&count]<class C> {
            if constexpr (requires { typename C::Subcomponents; })
               count += CountHeapRequests<typename C::Subcomponents>();
            else if constexpr (requires { typename C::HeapRequest; }) {
               if constexpr (CT::NotVoid<typename C::HeapRequest>)
                  ++count;
            }
         });
         return count;
      }

      /// MARK: CountHeapFooterRequests                                       
      /// Get the number of heap requests in the footer for chosen heap ID    
      template<Cid SID, CT::Typelist L = ComponentList>
      static consteval size_t CountHeapFooterRequests() {
         size_t count = 0;
         ForEach(L{}, [&count]<class C> {
            if constexpr (requires { typename C::Subcomponents; })
               count += CountHeapFooterRequests<SID, typename C::Subcomponents>();
            else if constexpr (requires { typename C::HeapRequest; }) {
               if constexpr (C::Id::template Contains<SID>
               and IsFooterRequest<typename C::HeapRequest>)
                  ++count;
            }
         });
         return count;
      }

      /// MARK: GetStackOffset                                                
      /// Go through all components until PICK is reached, and accumulate     
      /// the offset up to that point, to get the index in the stack tuple.   
      template<class PICK>
      static consteval size_t GetStackOffset() {
         static_assert(requires { typename PICK::StackRequest; },
            "Component data is not on the stack");

         size_t offset = 0;
         Inner::GetStackOffsetInner<PICK>(offset, ComponentList{});
         return offset;
      }
      
      /// MARK: FindProvider                                                  
      /// Get the type of heap/stack provider for a given ID                  
      ///   @tparam ID provider ID                                            
      ///   @return return type of the provider                               
      template<Cid SID, CT::Typelist L = ComponentList>
      static consteval auto FindProvider() {
         return ForEachConstOr(L{}, []<class C> {
            if constexpr (requires { typename C::Subcomponents; })
               return FindProvider<SID, typename C::Subcomponents>();
            else if constexpr (requires { typename C::StackProvider; }) {
               if constexpr (C::StackProvider::template Contains<SID>)
                  return Types<C> {};
               else
                  return No {};
            }
            else if constexpr (requires { typename C::HeapProvider; }) {
               if constexpr (C::HeapProvider::template Contains<SID>)
                  return Types<C> {};
               else
                  return No {};
            }
            else return No {};
         });
      }
      
      /// Get the set of providers for a list of IDs                          
      ///   @param ids provider IDs                                           
      ///   @return return the set of the providers, no duplicates            
      template<CT::Typelist L = ComponentList, CT::Typelist CARRY = Types<>, Cid ID1, Cid...IDN>
      static consteval auto FindProviders(Values<ID1, IDN...>&&) {
         constexpr auto p1 = FindProvider<ID1, L>();
         if constexpr (CARRY::template Contains<typename decltype(p1)::First>) {
            if constexpr (sizeof...(IDN))
               return FindProviders<L, CARRY>(Values<IDN...>{});
            else
               return CARRY {};
         }
         else {
            if constexpr (sizeof...(IDN))
               return FindProviders<L, decltype(CARRY{} + p1)>(Values<IDN...>{});
            else
               return CARRY{} + p1;
         }
      }

      /// MARK: DefineHeapHeader                                              
      /// Go through all relevant components for the dimension 'SID' and      
      /// accumulate their header heap requests into a byte amount.           
      ///   @return The size of the heap header for the dimension, in bytes.  
      ///      The header bytes are located relative to:                      
      ///         GetAllocation<SID>()->GetBlockStart()                       
      ///   @attention the resulting bytesize needs to be aligned to the      
      ///      alignment of the first type of the provider!                   
      template<Cid SID, CT::Typelist L = ComponentList>
      static consteval size_t DefineHeapHeader() {
         using PROVIDER = typename decltype(FindProvider<SID>())::First;
         size_t bytesize = 0;
         ForEach(L{}, [&bytesize]<class C> {
            if constexpr (requires { typename C::Subcomponents; })
               bytesize += DefineHeapHeader<SID, typename C::Subcomponents>();
            else if constexpr (requires { typename C::HeapRequest; }) {
               if constexpr (C::Id::template Contains<SID>) {
                  using R = typename C::HeapRequest;
                  if constexpr (IsRequestModifier<R>) {
                     if constexpr (R::AllocatedPerDimension and IsHeaderRequest<R>) {
                        // Multiply only by the number of dimensions    
                        // that are shared with the relevant provider.  
                        using INTERSECT = typename C::Id::template Intersect<typename PROVIDER::Id>;
                        bytesize += sizeof(TypeOf<R>) * INTERSECT::Count;
                     }
                  }
                  else bytesize += sizeof(R);
               }
            }
         });
         return bytesize;
      }      
      
      /// Go through all components until PICK is reached, and accumulate     
      /// the offset up to that point, to get the byte offset in the header   
      /// for the particular dimension 'SID'.                                 
      ///   @return The header offset, where PICK's data resides. The offset  
      ///      is relative to GetAllocation<SID>()->GetBlockStart()           
      template<class PICK, Cid SID, CT::Typelist L>
      static consteval auto GetHeapHeaderOffsetInner(size_t& offset) {
         return ForEachConstOr(L{}, [&offset]<class C> {
            if constexpr (requires { typename C::Subcomponents; })
               return GetHeapHeaderOffsetInner<PICK, SID, typename C::Subcomponents>(offset);
            else if constexpr (CT::DerivedFrom<C, PICK>) {
               // Target component reached, but there might be          
               // dimensional offset to consider.                       
               using R = typename C::HeapRequest;
               if constexpr (IsRequestModifier<R>) {
                  if constexpr(R::AllocatedPerDimension) {
                     using PROVIDER = typename decltype(FindProvider<SID>())::First;
                     using INTERSECT = C::Id::template Intersect<typename PROVIDER::Id>;
                     INTERSECT::ForEachConstOr([&offset]<Cid D> {
                        if constexpr (D == SID)
                           return true;
                        else {
                           offset += sizeof(TypeOf<R>);
                           return No {};
                        }
                     });
                  }
               }
               return true;
            }
            else if constexpr (requires { typename C::HeapRequest; }) {
               if constexpr (C::Id::template Contains<SID>) {
                  using R = typename C::HeapRequest;
                  if constexpr (IsRequestModifier<R>) {
                     if constexpr (R::AllocatedPerDimension and IsHeaderRequest<R>) {
                        // Multiply only by the number of dimensions    
                        // that are shared with the relevant provider.  
                        using PROVIDER = typename decltype(FindProvider<SID>())::First;
                        using INTERSECT = C::Id::template Intersect<typename PROVIDER::Id>;
                        offset += sizeof(TypeOf<R>) * INTERSECT::Count;
                     }
                  }
                  else offset += sizeof(R);
               }
               return No {};
            }
            else return No {};
         });
      }

      template<class PICK, Cid SID>
      static consteval size_t GetHeapHeaderOffset() {
         static_assert(requires { typename PICK::HeapRequest; },
            "Component data is not on the heap");
         static_assert(PICK::Id::template Contains<SID>,
            "The PICK must share the provided ID");

         using PICK_R = typename PICK::HeapRequest;
         static_assert(IsHeaderRequest<PICK_R>, "Not a header request, "
            "use GetHeapFooterOffset/GetHeapFooterOffsetGlobal instead"
         );
         
         size_t offset = 0;
         GetHeapHeaderOffsetInner<PICK, SID, ComponentList>(offset);
         return offset;
      }

      /// MARK: DefineHeapFooter                                              
      /// Go through all components relevant to the provided dimension SID    
      /// that have PerDimension modifier, and accumulate their heap          
      /// requests into a byte amount.                                        
      ///   @param count Footer can depend on a new reserved amount           
      ///   @param indirects Footer can depend on number of indirections      
      ///   @return The size of the heap footer for chosen dimension in bytes.
      ///      The footer starts at GetRawReserveEnd<SID>().                  
      template<Cid SID, CT::Typelist L = ComponentList>
      static constexpr size_t DefineHeapFooter(
         [[maybe_unused]] size_t const count,
         [[maybe_unused]] size_t const indirects
      ) noexcept {
         size_t bytesize = 0;
         ForEach(L{}, [&bytesize, &indirects, &count]<class C> {
            if constexpr (requires { typename C::Subcomponents; })
               bytesize += DefineHeapFooter<SID, typename C::Subcomponents>(count, indirects);
            else if constexpr (requires { typename C::HeapRequest; }) {
               using R = typename C::HeapRequest;
               if constexpr (IsLocalFooterRequest<R> and C::Id::template Contains<SID>) {
                  //if constexpr (R::AllocatedPerDimension) {
                     bytesize += sizeof(TypeOf<R>)
                        * (R::AllocatedPerElement     ? count / R::AllocatedPerElement : 1)
                        * (R::AllocatedPerIndirection ? indirects  : 1);
                  //}
               }
            }
         });
         return bytesize;
      }

      /// Go through all components with PerDimension modifier until PICK is  
      /// reached, and accumulate the offset up to that point, to get the byte
      /// offset in the heap for the particular dimension 'SID'.              
      ///   @param count Footer can depend on a new reserved amount           
      ///   @param indirects Footer can depend on number of indirections      
      ///   @return The heap byte offset, where PICK's data resides. Relative 
      ///      to GetRawReserveEnd<SID>().                                    
      template<class PICK, Cid SID>
      static constexpr size_t GetHeapFooterOffset(
         [[maybe_unused]] size_t const count,
         [[maybe_unused]] size_t const indirects
      ) noexcept {
         static_assert(requires { typename PICK::HeapRequest; },
            "Component data is not on the heap");
         static_assert(PICK::Id::template Contains<SID>,
            "The PICK must share the provided ID");

         using PICK_R = typename PICK::HeapRequest;
         static_assert(IsLocalFooterRequest<PICK_R>,
            "Not a local footer request, "
            "use GetHeapHeaderOffset/GetHeapFooterOffsetGlobal instead"
         );
         //static_assert(PICK_R::AllocatedPerDimension,
         //   "Not a PerDimension request, use GetHeapFooterOffsetGlobal instead");

         size_t offset = 0;
         Inner::GetHeapFooterOffsetInner<PICK, SID>(count, indirects, offset, ComponentList{});
         return offset;
      }

      /// MARK: DefineHeapFooterGlobal                                        
      /// Go through all components relevant to the provider associated with  
      /// dimension SID that have no PerDimension modifier, and accumulate    
      /// their heap requests into a byte amount.                             
      ///   @param count Footer can depend on a new reserved amount           
      ///   @return The size of the global heap footer for the provider       
      ///      associated with the dimension 'SID'. Given 'D' is the last     
      ///      dimension for that provider, the offset is relative to:        
      ///      GetRawReserveEnd<D>() + DefineHeapFooter<D>                    
      template<Cid SID, CT::Typelist L = ComponentList>
      static constexpr size_t DefineHeapFooterGlobal(
         [[maybe_unused]] size_t const count
      ) noexcept {
         size_t bytesize = 0;
         ForEach(L{}, [&bytesize, &count]<class C> {
            if constexpr (requires { typename C::Subcomponents; })
               bytesize += DefineHeapFooterGlobal<SID, typename C::Subcomponents>(count);
            else if constexpr (requires { typename C::HeapRequest; }) {
               using R = typename C::HeapRequest;
               if constexpr (IsGlobalFooterRequest<R> /*IsFooterRequest<R>*/) {
                  //if constexpr (not R::AllocatedPerDimension) {
                     static_assert(not R::AllocatedPerIndirection,
                        "Can't have a PerIndirection modifier without PerDimension modifier, "
                        "because indirections are individual to each dimension"
                     );
                     using PROVIDER  = typename decltype(FindProvider<SID>())::First;
                     using INTERSECT = C::Id::template Intersect<typename PROVIDER::Id>;
                     if constexpr (not INTERSECT::Empty)
                        bytesize += sizeof(TypeOf<R>) * (R::AllocatedPerElement ? count / R::AllocatedPerElement : 1);
                  //}
               }
            }
         });
         return bytesize;
      }

      /// Go through all components relevant to the provider associated with  
      /// dimension SID that have no PerDimension modifier, and accumulate    
      ///   @param count Footer can depend on a new reserved amount           
      ///   @return The size of the global heap footer for the provider       
      ///      associated with the dimension 'SID'. Given 'D' is the last     
      ///      dimension for that provider, the offset is relative to:        
      ///      GetRawReserveEnd<D>() + DefineHeapFooter<D>                    
      template<class PICK, Cid SID, CT::Typelist L>
      static constexpr auto GetHeapFooterOffsetGlobalInner(
         [[maybe_unused]] size_t const count, size_t& offset
      ) noexcept {
         return ForEachConstOr(L{}, [&offset, &count]<class C> {
            if constexpr (requires { typename C::Subcomponents; })
               return GetHeapFooterOffsetGlobalInner<PICK, SID, typename C::Subcomponents>(count, offset);
            else if constexpr (CT::DerivedFrom<C, PICK>)
               return true;
            else if constexpr (requires { typename C::HeapRequest; }) {
               using R = typename C::HeapRequest;
               if constexpr (IsGlobalFooterRequest<R> /*IsFooterRequest<R>*/) {
                  //if constexpr (not R::AllocatedPerDimension) {
                     /*static_assert(not R::AllocatedPerIndirection,
                        "Can't have a PerIndirection modifier without PerDimension modifier, "
                        "because indirections are individual to each dimension"
                     );*/
                     using PROVIDER  = typename decltype(FindProvider<SID>())::First;
                     using INTERSECT = C::Id::template Intersect<typename PROVIDER::Id>;
                     if constexpr (not INTERSECT::Empty)
                        offset += sizeof(TypeOf<R>) * (R::AllocatedPerElement ? count / R::AllocatedPerElement : 1);
                  //}
               }
               return No {};
            }
            else return No {};
         });
      }

      template<class PICK, Cid SID>
      static constexpr size_t GetHeapFooterOffsetGlobal(
         [[maybe_unused]] size_t const count
      ) noexcept {
         static_assert(requires { typename PICK::HeapRequest; },
            "Component data is not on the heap");

         using PICK_R = typename PICK::HeapRequest;
         static_assert(IsGlobalFooterRequest<PICK_R> /*IsFooterRequest<PICK_R>*/,
            "Not a global footer request, "
            "use GetHeapHeaderOffset/GetHeapFooterOffset instead"
         );
         /*static_assert(not PICK_R::AllocatedPerDimension,
            "PerDimension request, use GetHeapFooterOffset instead");
         static_assert(not PICK_R::AllocatedPerIndirection,
            "Can't have a PerIndirection modifier without PerDimension modifier, "
            "because indirections are individual to each dimension"
         );*/

         size_t offset = 0;
         GetHeapFooterOffsetGlobalInner<PICK, SID, ComponentList>(count, offset);
         return offset;
      }

      /// MARK: AccessStack                                                   
      /// Access a variable on the stack associated with a component          
      ///   @attention always returns a reference to valid memory             
      template<class PICK, class SELF>
      constexpr auto& AccessStack(this SELF&& self) noexcept {
         constexpr size_t IDX = GetStackOffset<PICK>();
         //auto& result = ::Langulus::get<IDX>(self.mStack).value;
         auto& result = TupleGet<IDX>(self.mStack);
         using RC = LglsMutIf(SELF, decltype(result));
         return const_cast<RC>(result);
      }

      /// MARK: AccessHeap                                                    
      /// Access a variable on the heap of a specified dimension, associated  
      /// with a component.                                                   
      ///   @attention always returns a pointer which may be null if container
      ///      is disowned, or hasn't been heap-allocated yet. This is the    
      ///      price you pay for keeping stuff on the heap - repeated safety  
      ///      checks. Another drawback is when cached variables, like hashes,
      ///      are cached only when containers aren't disowned, thus fallback 
      ///      to emergent behavior may occur, like hashes being recomputed   
      ///      on every demand.                                               
      ///   @attention footer access assumes initialized type and reserve
      ///      information. Local footers also require a non-null data pointer.
      template<CT::Component PICK, Cid SID, CT::Container SELF>
      constexpr auto* AccessHeap(this SELF&& self) assumptious {
         static_assert(requires { typename PICK::HeapRequest; },
            "Component data is not on the heap");
         static_assert(PICK::Id::template Contains<SID>,
            "The PICK must share the provided ID");

         LglsAssumeDev(self.template GetAllocationInner<SID>(),
            "Heap requests are available only when container has ownership. "
            "Make sure you access them only then, and fallback to emergent "
            "behavior otherwise, if that's possible."
         );

         using R = typename PICK::HeapRequest;
         if constexpr (IsFooterRequest<R>) {
            const auto reserved = [&] {
               if constexpr (requires { self.GetReservedInner(); })
                  return self.GetReservedInner();
               else
                  return self.GetReserved();
            }();

            // Access footer heap                                       
            if constexpr (R::AllocatedPerDimension) {
               // Local footer, positioned after each dimension data    
               size_t const indirects = self.template GetIndirections<SID>();
               size_t const stride = self.template GetStride<SID>();
               size_t const offset = GetHeapFooterOffset<PICK, SID>(reserved, indirects);
               const auto heap = self.template GetRawAs<uint8_t, SID>();
               LglsAssumeDev(heap, "Cannot access a heap footer without allocated data");
               using RC = LglsMutIf(SELF, TypeOf<R>*);
               return reinterpret_cast<RC>(heap + reserved * stride + offset);
            }
            else {
               // Global footer, positioned after the last dimension    
               using PROVIDER = typename decltype(FindProvider<SID>())::First;
               constexpr Cid LAST_ID = PROVIDER::Id::Last;
               size_t const indirects = self.template GetIndirections<LAST_ID>();
               size_t const stride = self.template GetStride<LAST_ID>();
               size_t const offset_local = DefineHeapFooter<LAST_ID>(reserved, indirects);
               size_t const offset_global = GetHeapFooterOffsetGlobal<PICK, SID>(reserved);
               const auto heap = self.template GetRawAs<uint8_t, LAST_ID>();
               using RC = LglsMutIf(SELF, TypeOf<R>*);
               return reinterpret_cast<RC>(heap + reserved * stride + offset_local + offset_global);
            }
         }
         else {
            // Access header heap                                       
            constexpr size_t offset = GetHeapHeaderOffset<PICK, SID>();
            const auto al   = self.template GetAllocationInner<SID>();
            const auto heap = al->GetBlockStart();
            using RC = LglsMutIf(SELF, R*);
            return reinterpret_cast<RC>(heap + offset);
         }
      }

      /// Often used to clear global heap footers upon allocation             
      template<class SELF>
      constexpr void ConstructHeapRequestGlobal(this SELF&& self) noexcept {
         ForEach(ComponentList{}, [&]<class C>{
            if_available_gcc(C::template ConstructHeapRequestGlobal<SELF>)();
         });
      }

      /// Often used to clear local heap footers upon allocation              
      ///   @attention works in one dimension at a time!                      
      template<Cid SID, class SELF>
      constexpr void ConstructHeapRequestPerDimension(this SELF&& self) noexcept {
         ForEach(ComponentList{}, [&]<class C>{
            if_available_gcc(C::template ConstructHeapRequestPerDimension<SID, SELF>)();
         });
      }

      /// Default-construct all components                                    
      template<class SELF>
      constexpr void ConstructDefault(this SELF&& self) noexcept {
         ForEach(ComponentList{}, [&]<class C>{
            if_available_gcc(C::template ConstructDefault<SELF>)();
         });
      }

      /// Empty movable heaps retain capacity only for same-type ownership transfers.
      template<class TO, Cid SID = 0, CT::Intent I> requires CT::Container<I>
      static constexpr bool TransfersEmptyHeap(I const& intent) noexcept {
         using FROM = Decvq<Deref<Deint<I>>>;
         if constexpr (CT::Moved<I> or CT::Abandoned<I>) {
            if constexpr (CT::HasImmovableHeap<I>)
               return intent->template GetAllocation<SID>() != nullptr;
            else if constexpr (Exact<TO, FROM> and CT::OwnedStrong<FROM>
            and FROM::CountHeapProviders() == 1 and FROM::CanBeDisowned
            and requires { intent->template GetAllocation<SID>(); })
               return not intent->IsDisowned() and intent->template GetAllocation<SID>() != nullptr;
         }
         return false;
      }

      /// MARK: Absorb                                                        
      /// Call ConstructFrom in all components that implement it.             
      /// Fallback to ConstructDefault otherwise.                             
      template<CT::Container SELF, CT::Container FROM>
      constexpr void Absorb(this SELF& self, FROM&& intent) {
         /*static_assert(CT::Handle<SELF> or CT::Contiguous<SELF> == CT::Contiguous<FROM>,
            "You can't absorb from containers with different contiguousness");*/ //TODO causes circular dependency due to ::std::contiguous_range and IterateRange

         decltype(auto) from = DeintCast(intent);
         using I = IntentOf(intent);
         using IT = Decvq<Deref<Deint<I>>>;

         /*if constexpr (not CT::Handle<SELF>) {
            if (from.IsEmpty()) {
               // If source is empty, we copy only the type and the     
               // unconstrained state. Everything else is defaulted.    
               ForEach(ComponentList{}, [&self,&intent]<class C>{
                  if constexpr (requires { &C::template GetState<SELF>; }
                            or  requires { &C::template GetType<0, SELF>; }) {
                     if_available_gcc(C::template ConstructFrom<SELF, I>)(FWDIntent(intent));
                  }
                  else if_available_gcc(C::template ConstructDefault<SELF>)();
               });
               return;
            }
         }*/

         ForEach(ComponentList{}, [&self,&intent]<class C>{
                 if_available_gcc(C::template ConstructFrom<SELF, I>)(FWDIntent(intent));
            else if_available_gcc(C::template ConstructDefault<SELF>)();
         });


         if constexpr (CT::Abandoned<I>) {
            // Make sure we disown an abandoned container at the end    //TODO combine branches
            // If container is not disownable, it is every component's  
            // responsibility to remain in a disowned state.            
            if (not from.IsEmpty() or (not CT::HasImmovableHeap<I>
            and TransfersEmptyHeap<SELF>(FWDIntent(intent)))) {
               if_available(from.EnableDisowned());
            }
         }
         else if constexpr (CT::Moved<I>) {
            // Make sure we reset everything after movement concludes   
            if_available(from.ResetState());
         }

         // Count is responsible for deep ownership, it has to       
         // be reset on move to disable destruction in 'from'.       //TODO combine branches
         if constexpr (CT::Moved<I>) {
            // Moving                                                
            if_available(from.SetCountInner(0));
         }
         else if constexpr (CT::Abandoned<I> and CT::OwnedDeepStrong<I>) {
            // Abandoning                                            
            if constexpr (not IT::CanBeDisowned) {
               // In case source is not disownable, this component   
               // must make sure to reset relevant properties.       
               if_available(from.SetCountInner(0));
            }
         }

      
         if constexpr (CT::Moved<I> and CT::OwnedStrong<I>) {//TODO combine branches
            // We are moving 'from'. If it is owned on destruction,  
            // it needs to be fully reset.                           
            if_available(from.SetHeapInner(nullptr));//TODO for all dimensions?
         }
         else if constexpr (CT::Abandoned<I> and CT::OwnedStrong<I>) {
            // We are abandoning 'from'.                             
            // First and foremost, if 'from' supports State::Disowned
            // we do just that in the last ownership component.      
            // If disownment is not supported, we need to reset all  
            // properties responsible for dereferencing and          
            // destruction. This will be done in their respective    
            // components, if possible:                              
            //    1. Allocation responsible for shallow ownership    
            //    2. Count responsible for deep ownership            
            if constexpr (not IT::CanBeDisowned
            and (not requires { from.SetCountInner(0); }
                  or IT::CountHeapRequests())
            ) {
               // Some monocontainers have no variable count, and in 
               // some cases the heap pointer is used to specify the 
               // count of 1. In these cases, this component is      
               // responsible to reset the pointer. Same applies in  
               // the cases where vital properties are positioned on 
               // the heap (CountHeap/HashHeap/OwnershipDeepHeap)    
               from.SetHeapInner(nullptr);
            }
         }
         if constexpr (I::ResetsOnMove())//TODO combine branches
            if_available(from.SetHashInner(1)); //TODO for all dimensions?


         if constexpr (I::ResetsOnMove()) {
            if_available(from.SetCoverageTableInner(nullptr));//TODO for all dimensions?
            if_available(from.SetHashTableInner(nullptr));//TODO for all dimensions?
         }

         if constexpr (I::ResetsOnMove() or (CT::Abandoned<I> and not IT::CanBeDisowned)) {
            // Transfer ownership if we can, otherwise refer         
            if_available(from.SetAllocationInner(nullptr))//TODO for all dimensions?

               // Transfer ownership if we can, otherwise refer         
               // Deep ownership can be reset in two ways: either reset 
               // the entries pointer, or reset the count.              
               if constexpr (CT::HasVariableCount<I>) {
                  //LglsAssumeDev(from.IsEmpty(),
                  //   "Remote count should've been reset prior to this call");
               }
               else if_available(from.SetEntriesInner(nullptr))//TODO for all dimensions?
               else {
                  // Note: reaching this branch guarantees that source  
                  // isn't emergently owned!                            
                  if constexpr (not CT::HeapAllocated<I>) {
                     // Source is stack-allocated. We can transfer      
                     // ownership by simply zeroing the source pointer. 
                     if_available(from.GetStackInner() = nullptr);
                  }
               }

         }

         if constexpr (I::ResetsOnMove()) {
            if_available(from.SetReservedInner(0));
            if_available(from.SetChargeInner({}));

            if constexpr (CT::TagErased<I>)
               from.SetTagInner({}); //TODO for all dimensions?

            if constexpr (CT::TypeErased<I>) {
               GetDimensions().ForEach([&from]<Cid ID> {
                  from.template SetTypeInner<ID>(DMeta{});
               });
            }

            if constexpr (CT::VerbErased<I>)
               from.SetVerbInner({}); //TODO for all dimensions?
         }
         else if constexpr (CT::Abandoned<I> and CT::HasImmovableHeap<IT>
         and CT::OwnedStrong<I> and not IT::CanBeDisowned) {
            from.SetCountInner(0);
            from.SetReservedInner(0);
            from.SetHeapInner(nullptr);
         }

         if constexpr (CT::HasImmovableHeap<SELF> and CT::HasImmovableHeap<IT>
         and (CT::Moved<I> or CT::Abandoned<I>))
            self.ReparentLinkedPages();
      }

      /// MARK: SliceFrom                                                     
      /// Call SliceFrom in all components that implement it.                 
      /// Fallback to ConstructDefault otherwise.                             
      template<Cid ID, CT::Container SELF, CT::Container FROM>
      constexpr void SliceFrom(this SELF& self, FROM&& from) {
         using I = IntentOf(from);
         //static_assert(CT::Handle<SELF>);//TODO why was this here?
         static_assert(CT::Disowned<I>, "Slicing supports only disownment for now");
         ForEach(ComponentList{}, [&]<class C>{
                 if_available_gcc(C::template SliceFrom<ID, SELF, I>)(FWDIntent(from));
            else if_available_gcc(C::template ConstructDefault<SELF>)();
         });
      }

      /// MARK: Swap                                                          
      /// Swaps the immediate contents of two compatible containers           
      constexpr void Swap(Container& other) noexcept {
         mStack.Swap(other.mStack);
      }

      /// MARK: Destroy                                                       
      /// Call Destroy in all components that implement it.                   
      /// You have to call it manually in your container's destructor, so     
      /// that 'deducing this' works appropriately.                           
      ///   @attention disowned containers are never destroyed                
      template<class SELF>
      constexpr void Destroy(this SELF& self) {
         if not consteval {
            if (self.IsDisowned())
               return;

            if constexpr (CT::HasImmovableHeap<SELF>)
               self.ReleaseLinkedPages();

            // Notice it executes in reverse                            
            ForEach(Reverse(ComponentList{}), [&]<class C> {
               if_available_gcc(C::template Destroy<SELF>)();
            });
         }
      }

      /// MARK: Free                                                          
      /// Call Free in all components that implement it.                      
      /// Always do it in reverse order!                                      
      ///   @attention disowned containers are never dereferenced             
      template<bool DEALLOCATE = true, class SELF>
      constexpr void Free(this SELF& self) {
         if not consteval {
            if (self.IsDisowned())
               return;

            if constexpr (DEALLOCATE and CT::HasImmovableHeap<SELF>)
               self.ReleaseLinkedPages();

            // Notice it executes in reverse                            
            ForEach(Reverse(ComponentList{}), [&]<class C> {
               if_available_gcc(C::template Free<DEALLOCATE, SELF>)();
            });
         }
      }

      /// MARK: Keep                                                          
      /// Call Keep in all components that implement it.                      
      ///   @attention disowned containers are never referenced               
      template<class SELF>
      constexpr void Keep(this SELF& self) {
         if not consteval {
            if (self.IsDisowned())
               return;

            ForEach(ComponentList{}, [&]<class C> {
               if_available_gcc(C::template Keep<SELF>)();
            });
         }
      }

   public: // public because it is used from serialization routines
      /// MARK: GetHandle                                                     
      /// Get a handle to the first element(s). Very useful for internal use. 
      ///   @attention element might be uninitialized if C is discontiguous   
      ///   @attention handle should encompass all dimensions                 
      ///   @tparam AS the handle type, or void to decide automatically       
      ///   @return the handle to the first element                           
      template<class AS = void, CT::NotHandle C>
      decltype(auto) GetHandle(this C&& self) {
         static_assert(CT::Handle<AS> or CT::Void<AS>,
            "Must be either a handle or void (which will use DecideHandle");
         static_assert(not CT::Reference<AS>, "Strip references first");
         static_assert(CT::Dense<AS>,         "Must be dense");

         if constexpr (CT::Void<AS>)
            return DecideHandle<C> {self};
         else
            return AS {self};
      }

      /// No-op in case C is already a handle                                 
      template<class = void, CT::Handle C>
      constexpr C&& GetHandle(this C&& self) noexcept {
         return LglsFwd(self);
      }
      
      /// MARK: GetSlice                                                      
      /// Get a handle to the first element(s) chosen dimension               
      ///   @attention element might be uninitialized if C is discontiguous   
      ///   @tparam AS the handle type, or void to decide automatically       
      ///   @return the handle to the first element                           
      template<Cid SID, class AS = void, CT::NotHandle C>
      decltype(auto) GetSlice(this C&& self) {
         static_assert(CT::Handle<AS> or CT::Void<AS>,
            "Must be either a handle or void (which will use DecideSlice");
         static_assert(not CT::Reference<AS>, "Strip references first");
         static_assert(CT::Dense<AS>,         "Must be dense");

         if constexpr (CT::Void<AS>)
            return Deref<decltype(Fake<DecideHandle<C>>().template PickDimension<SID>())> {Slice<SID>, self};
         else
            return AS {Slice<SID>, self};
      }

      /// If C is already a handle, pick a slice from it                      
      template<Cid SID, class = void, CT::Handle C>
      decltype(auto) GetSlice(this C&& self) {
         return self.template PickDimension<SID>();
      }
      
      /// MARK: Apply                                                         
      /// Visit all element's handles and perform a function on them.         
      /// Handles both linear and non-linear containers gracefully.           
      ///   @tparam SKIP_EMPTY whether or not to skip empty elements inside   
      ///      maps/sets. If set to false, you have to check whether the      
      ///      current lambda argument is `if constexpr(LglsSupported)`       
      ///   @param lambda the function to perform. If the lambda returns bool,
      ///      you can end the loop early by returning false.                 
      ///   @param cookie the element/hash table spot to start off from       
      ///   @attention this will ignore any ordering                          
      ///   @attention assumes container isn't empty                          
      ///   @note when applying only to the keys/values of a map, you should  
      ///      first slice the map in the desired dimension, and then Apply   
      ///      for better overall performance.                                
      template<bool SKIP_EMPTY = true, CT::Container C>//TODO reverse?
      void Apply(this C& self, auto&& lambda, [[maybe_unused]] size_t cookie = 0) {
         LglsAssumeDevAndBreak(not self.IsEmpty(), "Make sure container isn't empty");

         if constexpr (CT::Handle<C>)
            lambda(self);
         else if constexpr (CT::ContainsOne<C>)
            lambda(self.GetHandle());
         else if constexpr (CT::HasImmovableHeap<C>) {
            auto* links = self.GetPages();
            LglsAssumeDev(links, "Missing immovable page links");
            if (links->next) {
               LglsAssumeDev(cookie < self.GetReserved(), "Limp cookie (immovable)");

               auto* page = &self;
               while (page) {
                  auto reserved = page->GetReservedInner();
                  if constexpr (CT::NullTerminated<C>) {
                     if (reserved)
                        --reserved;
                  }

                  if (cookie < reserved) {
                     auto const beg = page->GetHandle();
                     auto item = beg + cookie;
                     auto const end = item + (reserved - cookie);

                     while (item != end) {
                        if (page->IsSlotOccupied(item - beg)) {
                           if constexpr (CT::Bool<decltype(lambda(item))>) {
                              if (not lambda(item))
                                 return;
                           }
                           else lambda(item);
                        }
                        else if constexpr (not SKIP_EMPTY) {
                           if constexpr (CT::Bool<decltype(lambda(No{}))>) {
                              if (not lambda(No{}))
                                 return;
                           }
                           else lambda(No{});
                        }

                        ++item;
                     }
                     cookie = 0;
                  }
                  else cookie -= reserved;

                  links = page->GetPages();
                  page = static_cast<C*>(links->next);
               }
               return;
            }
            LglsAssumeDev(cookie < self.GetReserved(), "Limp cookie (nonlinear)");
            auto* raw = self.template GetRaw<>();
            [[maybe_unused]] size_t scanned = 0;
            [[maybe_unused]] size_t const scannedMax = self.GetCount();
            for (size_t slot = cookie; slot < self.GetReserved(); ++slot) {
               if (self.IsSlotOccupied(slot)) {
                  auto item = self.GetHandleFromPointer(raw + slot);
                  if constexpr (CT::Bool<decltype(lambda(item))>) {
                     if (not lambda(item))
                        return;
                  }
                  else lambda(item);

                  if constexpr (SKIP_EMPTY) {
                     ++scanned;
                     if (scanned == scannedMax)
                        return;
                  }
               }
               else if constexpr (not SKIP_EMPTY) {
                  if constexpr (CT::Bool<decltype(lambda(No{}))>) {
                     if (not lambda(No{}))
                        return;
                  }
                  else lambda(No{});
               }
            }
         }
         else {
            auto item = self.GetHandle() + cookie;

            if constexpr (CT::IndexedLinearly<C>) {
               // Iterate a contiguous array of elements                
               LglsAssumeDev(cookie < self.GetCount(), "Limp cookie (linear)");
               auto const end = item + (self.GetCount() - cookie);

               while (item != end) {
                  if constexpr (CT::Bool<decltype(lambda(item))>) {
                     if (not lambda(item))
                        return;
                  }
                  else lambda(item);
                  ++item;
               }
            }
            else if constexpr (CT::IndexedTable<C>) {
               // Iterate a hash/coverage table - some cells might be   
               // empty, thus container might not be a contiguous array 
               LglsAssumeDev(cookie < self.GetReserved(), "Limp cookie (nonlinear)");
               auto const beg = self.GetHandle();
               auto const end = item + (self.GetReserved() - cookie);

               /*const auto tableBeg = self.GetHashTableInner() + cookie;
               const auto tableEnd = tableBeg + (self.GetReserved() - cookie);
               auto table = tableBeg;*/
               [[maybe_unused]] size_t scanned = 0;
               [[maybe_unused]] size_t const scannedMax = self.GetCount();
               while (item != end) {
                  if (self.IsSlotOccupied(item - beg)) {
                     if constexpr (CT::Bool<decltype(lambda(item))>) {
                        if (not lambda(item))
                           return;
                     }
                     else lambda(item);

                     if constexpr (SKIP_EMPTY) {
                        ++scanned;
                        if (scanned == scannedMax)
                           return;
                     }
                  }
                  else if constexpr (not SKIP_EMPTY) {
                     if constexpr (CT::Bool<decltype(lambda(No{}))>) {
                        if (not lambda(No{}))
                           return;
                     }
                     else lambda(No{});
                  }

                  ++item;
                  //++table;
               }
            }
            else static_assert(false, "Indexed scheme not implemented");
         }
      }

      /// Get pointer to the first element for the given dimension.           
      /// This is a lower-level routine that does only sparseness checking.   
      /// No conversion or copying occurs, only pointer arithmetic.           
      ///   @attention no type-safety                                         
      ///   @attention assumes the container is typed                         
      ///   @attention assumes the container has valid memory                 
      ///   @tparam AS the type of data we're accessing - use void to use the 
      ///      type of the container, if statically typed                     
      ///   @tparam SID can be used to access specific dimension              
      ///   @return pointer to the first element of the desired dimension     
      template<class AS = void, Cid SID = 0, CT::Container C>// requires Relevant<SID>
      auto* Get(this C&& self) {
         static_assert(not CT::Handle<AS>,    "AS can't be a handle");
         static_assert(not CT::Reference<AS>, "Strip references first");

         if_constexpr_type_erased(C) {
            using TH   = Tif<CT::Void<AS>, void, AS>;
            using THP  = LglsMutIf(C, TH*);
            void* heap = DecvqAllCast(self.template GetRaw<SID>());
      
            const auto T = self.template GetType<SID>();
            LglsAssumeDev(T, "Block is not typed");

            if constexpr (CT::Void<AS>) {
               // Unknown type, just return the heap pointer            
               return heap;
            }
            else {
               // Casting to a desired runtime type                     
               bool custom_pointer_encountered;
               const auto indirections = T.GetIndirections(custom_pointer_encountered);

               if (indirections == IndirectsOf<TH>) {
                  // No difference in indirections                      
                  return static_cast<THP>(heap);
               }
               else if (indirections > IndirectsOf<TH>) {
                  if (indirections == IndirectsOf<THP> and not custom_pointer_encountered) {
                     // If we're going to add the same pointer later,   
                     // then avoid dereferencing altogether.            
                     // Unfortunately this can't support packed pointers
                     /*LglsAssert(not custom_pointer_encountered, 
                        "Custom pointer detected, use Cast instead of As/Get",
                        ", when trying to convert: ", T, " to ", MetaDataOf<THP>());*/
                     LglsAssumeDev(T.IsSame(MetaDataOf<THP>()), "Type mismatch",
                        ": ", T, " not same as ", MetaDataOf<THP>());
                     return *static_cast<THP*>(heap);
                  }

                  // We need to dereference. Supports packed pointers   
                  auto diff = indirections - IndirectsOf<TH>;
                  auto denser = self.template GetDense<SID>(diff);
                  return static_cast<THP>(denser.data/*GetRaw()*/);
               }
               else {
                  // We are allowed to add one additional indirection   
                  LglsAssumeDev(indirections + 1 == IndirectsOf<TH>,
                     "Too many indirections");
                  return static_cast<THP>(heap);
               }
            }
         }
         #if not LANGULUS(FORCE_TYPE_ERASURE)
         else {
            using TC   = LglsMutIf(C, TypeOf<C, SID>);
            using TCP  = LglsMutIf(C, TC*);
            using TH   = Tif<CT::Void<AS>, TC, AS>;
            using THP  = LglsMutIf(C, TH*);
            auto* heap = DecvqAllCast(self.template GetRaw<SID>());
      
            // Casting to a desired static type                         
            if constexpr (IndirectsOf<TC> == IndirectsOf<TH>) {
               // No difference in indirections                         
               return const_cast<THP>(static_cast<DecvqAll<THP>>(heap));
            }
            else if constexpr (IndirectsOf<TC> > IndirectsOf<TH>) {
               // We need to dereference. Can be done without a         
               // reinterpret_cast, and thus be constexpr-friendly.     
               // Supports packed pointers as well.                     
               return static_cast<THP>(DenseCast<IndirectsOf<TC> - IndirectsOf<TH>>(heap));
            }
            else {
               // We are allowed to add one additional indirection      
               static_assert(IndirectsOf<TCP> == IndirectsOf<TH>,
                  "Too many indirections");
               static_assert(CT::Sparse<TH>,
                  "Casting to a dense shouldn't happen here");
               return static_cast<LglsMutIf(C, TH)>(heap);
            }
         }
         #endif
      }

      /// Get first element as a handle, or any desired wrapping type.        
      /// Conversion or copying may occur depending on type.                  
      ///   @attention will throw if incompatible type is provided            
      ///   @tparam AS the type we're wrapping in                             
      ///   @tparam SID can be used to access specific dimension. It is       
      ///      irrelevant if AS is a handle.                                  
      ///   @return the element, as a reference if possible                   
      template<CT::NotVoid AS, Cid SID = 0, CT::Contiguous C>
      decltype(auto) As(this C&& self) {
         static_assert(not CT::Reference<AS>, "Strip references first");

         if constexpr (CT::Handle<AS>)
            return self.template GetHandle<AS>();
         else {
            // Access directly or wrapped in a container                
            if constexpr (CT::Pair<AS>) {
               // User desires a pair, so we give them a pair           
               //static_assert(Shared, "Indexing must be shared to access as a pair");
               using AS1 = TypeOf<AS, 0>;
               using AS2 = TypeOf<AS, 1>;
               return AS {
                  self.template As<Decvq<Deref<AS1>>, SID + 0>(),
                  self.template As<Decvq<Deref<AS2>>, SID + 1>()
               };
            }
            else if_constexpr_type_erased(C) {
               auto type = self.template GetType<SID>();
               auto requested = MetaDataOf<AS>();
               if constexpr (::std::is_class_v<Decay<AS>> and IndirectsOf<AS> <= 1
               and not CT::CustomPointer<AS>) {
                  if (not type.Is(requested) and self.GetCount()) {
                     auto base = self.template GetDense<SID>().GetBase(requested.GetOrigin());
                     LglsAssert(base, "Type mismatch", ": ", type, " has no base ", requested);
                     if constexpr (CT::Dense<AS>) {
                        LglsAssert(base.data, "Dereferencing null base pointer");
                        return *static_cast<LglsMutIf(C, AS*)>(base.data);
                     }
                     else return static_cast<LglsMutIf(C, Deptr<AS>*)>(base.data);
                  }
               }
               LglsAssert(type.Is(requested), 
                  "Type mismatch", ": ", type, " not akin to ", requested);

               // Access directly                                       
               if constexpr (CT::Dense<AS> or CT::CustomPointer<AS>)
                  return *self.template Get<AS, SID>();
               else
                  return self.template Get<Deptr<AS>, SID>();
            }
            #if not LANGULUS(FORCE_TYPE_ERASURE)
            else {
               using T = TypeOf<C, SID>;

               if constexpr (Akin<T, AS>) {
                  // Access directly                                    
                  if constexpr (CT::Dense<AS> or CT::CustomPointer<AS>)
                     return *self.template Get<AS, SID>();
                  else
                     return self.template Get<Deptr<AS>, SID>();
               }
               else if constexpr (CT::DerivedFrom<T, AS>) {
                  // Access by upcast                                   
                  if constexpr (CT::Dense<AS, T>) {
                     if constexpr (CT::Mutable<C, AS>)
                        return DecvqAllCast(static_cast<AS const&>(*self.template Get<T, SID>()));
                     else
                        return static_cast<AS const&>(*self.template Get<T, SID>());
                  }
                  else {
                     if constexpr (CT::Mutable<C, Deptr<AS>>)
                        return DecvqAllCast(static_cast<ConstAll<AS >>(*self.template Get<T, SID>()));
                     else
                        return static_cast<ConstAll<AS >>(*self.template Get<T, SID>());
                  }
               }
               else if constexpr (CT::DerivedFrom<AS, T>) {
                  // Access by downcast                                 
                  if constexpr (CT::Dense<AS, T>) {
                     if constexpr (CT::Mutable<C, AS>)
                        return DecvqAllCast(*dynamic_cast<ConstAll<AS*>>( self.template Get<T, SID>()));
                     else
                        return *dynamic_cast<ConstAll<AS*>>( self.template Get<T, SID>());
                  }
                  else {
                     if constexpr (CT::Mutable<C, Deptr<AS>>)
                        return  DecvqAllCast(dynamic_cast<ConstAll<AS >>(&DenseCast(self.template Get<T, SID>())));
                     else 
                        return  dynamic_cast<ConstAll<AS >>(&DenseCast(self.template Get<T, SID>()));
                  }
               }
               else {
                  // Wrap in a container                                
                  static_assert(CT::DeepDense<AS>, "Type mismatch");
                  using H = DecideHandle<C>;
                  if constexpr (CT::Pair<H> and not CT::Pair<AS>) {
                     //TODO magic numbers here, use H::PickDimension?
                     if constexpr (SID == 0)
                        return Decvq<AS> {Langulus::Absorb, self.template As<typename H::KeyHandle, 0>()};
                     else if constexpr (SID == 1)
                        return Decvq<AS> {Langulus::Absorb, self.template As<typename H::ValHandle, 1>()};
                     else
                        static_assert(false, "Unsupported SID");
                  }
                  else return Decvq<AS> {Langulus::Absorb, self.template As<H, SID>()};
               }
            }
            #endif
         }
      }

      template<CT::Void AS, Cid SID = 0, class C>
      auto As(this C&& self) -> LglsMutIf(C, void*) {
         return self.template GetRawVoid<SID>();
      }

      /// MARK: AssignAbsorb                                                  
      /// Call AssignFrom in all components that implement it.                
      template<CT::Container LHS, CT::Container RHS>
      constexpr LHS& AssignAbsorb(this LHS& self, RHS&& rhs) {
         //TODO pinnables
         //static_assert(CT::Contiguous<LHS> == CT::Contiguous<RHS>,
          //  "You can't assign-absorb from containers with different contiguousness"); //TODO causes circular dependency due to ::std::contiguous_range and IterateRange

         decltype(auto) from = DeintCast(rhs);
         // Make sure 'lhs' and 'rhs' are different instances,          
         // otherwise we lose rhs if we free lhs, and we _have_ to      
         // free lhs in order to overwrite it with rhs.                 
         if (static_cast<const void*>(&self) == static_cast<const void*>(&from))
            return self;

         if (not self.CheckIfTypesAreCompatible(from)) {
            // Free old data after the check, cuz it might throw, and   
            // we don't want to modify container if it does.            
            self.Free();

            // We have to reset memory and type                         
            if_available(self.ResetAllAllocations());
            if_available(self.ResetAllTypes());
         }
         else {
            // Free old data after the check, cuz it might throw, and   
            // we don't want to modify container if it does.            
            self.Free();

            if_available(self.ResetCount()); //TODO not redundant! but why? shouldn't Free set it either way?
         }

         self.Absorb(LglsFwd(rhs));
         return self;
      }

      /// Check if container has missing past/future in any nested container  
      template<class SELF>
      constexpr bool IsMissingDeep(this SELF const& self) noexcept {
         if constexpr (SELF::CanBeMissing) {
            // Check locally first                                      
            if (self.IsMissing())
               return true;
         }

         // Then dig deeper                                             
         if_constexpr_type_erased(SELF) {
            auto const type = self.GetType();
            if (not type.IsDeep())
               return false;

            bool result = false;
            auto method = type.GetMethod("IsMissingDeep");
            LglsAssumeDev(method, "Deep type has no reflected IsMissingDeep method");
            self.Apply([&result,&method](auto const& item) noexcept {
               method->invoke(item.GetRawVoid(), nullptr, &result);
               return not result;
            });
            return result;
         }
         #if not LANGULUS(FORCE_TYPE_ERASURE)
         else if constexpr (CT::Deep<TypeOf<SELF>>) {
            for (auto const& item : self) {
               if (DenseCast(item).IsMissingDeep())
                  return true;
            }
         }
         #endif
         return false;
      }

      /// Interprets the container as another container. Guaranteed to be     
      /// most efficient when both are binary-compatible. Otherwise, a        
      /// shallow disowned copy shall occur, resulting in an immutable        
      /// view of SELF in a temporary instance of AS.                         
      //TODO use start_lifetime_as when finally available for clang           
      template<CT::Container AS, class SELF> requires CT::NoIntent<AS>
      decltype(auto) ReinterpretAs(this SELF&& self) {
         if constexpr (Same<SELF, AS>) {
            // Nothing to do                                            
            return LglsFwd(self);
         }
         else if constexpr (Same<CT::ReflectedAs<Decay<SELF>>, CT::ReflectedAs<Decay<AS>>>) {
            // Containers are binary-compatible, as long as they are    
            // of the same type                                         
            if constexpr (CT::TypeErased<AS> and not CT::TypeErased<SELF>) {
               // Reinterpret to a type-erased equivalent is always     
               // permitted                                             
               return *reinterpret_cast<LglsMutIf(SELF, AS*)>(&self);
               //return *::std::start_lifetime_as<LglsMutIf(SELF, AS*)>(&self);
            }
            else if constexpr (CT::TypeErased<SELF>) {
               // Runtime type checks are required                      
               static_assert(not CT::TypeErased<AS>,
                  "Can't interpret to a type-erased equivalent");
               
               if constexpr (CT::Multidimensional<SELF>) {
                  // Multidimensional runtime check                     
                  static_assert(DimensionMatch<SELF, AS>,
                     "Dimension mismatch");
                     
                  SELF::Dimensions::ForEach([]<Cid D> {//TODO i'm tired of making these checks all over the place, just place them somewhere
                     static_assert(Same<TypeOf<SELF, D>, TypeOf<AS, D>>,
                        "Type mismatch in particular dimension"
                     );
                  });
                  return *reinterpret_cast<LglsMutIf(SELF, AS*)>(&self);
                  //return *::std::start_lifetime_as<LglsMutIf(SELF, AS*)>(&self);
               }
               else {
                  // Simple runtime check                               
                  static_assert(Same<TypeOf<SELF>, TypeOf<AS>>, "Type mismatch");
                  return *reinterpret_cast<LglsMutIf(SELF, AS*)>(&self);
                  //return *::std::start_lifetime_as<LglsMutIf(SELF, AS*)>(&self);
               }
            }
            else if constexpr (CT::Multidimensional<SELF>) {
               // Multidimensional compile-time check                   
               static_assert(DimensionMatch<SELF, AS>,
                  "Dimension mismatch");

               SELF::Dimensions::ForEach([]<Cid D> {
                  static_assert(Same<TypeOf<SELF, D>, TypeOf<AS, D>>,
                     "Type mismatch in particular dimension"
                  );
               });
               return *reinterpret_cast<LglsMutIf(SELF, AS*)>(&self);
               //return *::std::start_lifetime_as<LglsMutIf(SELF, AS*)>(&self);
            }
            else {
               // Simple compile-time check                             
               static_assert(Same<TypeOf<SELF>, TypeOf<AS>>, "Type mismatch");
               return *reinterpret_cast<LglsMutIf(SELF, AS*)>(&self);
               //return *::std::start_lifetime_as<LglsMutIf(SELF, AS*)>(&self);
            }
         }
         else {
            // Containers aren't binary compatible.                     
            // Do a disowned shallow copy to represent data.            
            return Decay<AS> {Langulus::Absorb, Disown(self)};
         }
      }
   };
}

namespace Langulus
{
   /// MARK: Loop control                                                     
   /// Loop controls from inside ForEach lambdas when iterating containers    
   struct LoopControl {
      enum Command : int {
         Break = 0,     // Break the loop                               
         Continue = 1,  // Continue the loop                            
         Repeat = 2,    // Repeat the current element                   
         Discard = 3,   // Remove the current element                   
         NextLoop = 4   // Skip to next function in the ForEach         
      } mControl;

      LoopControl() = delete("Command has to be specified");

      constexpr LoopControl(bool a) noexcept
         : mControl {static_cast<Command>(a)} {}
      constexpr LoopControl(Command a) noexcept
         : mControl {a} {}

      explicit constexpr operator bool() const noexcept {
         return mControl == Continue or mControl == Repeat;
      }

      constexpr bool operator == (const LoopControl&) const noexcept = default;
   };

   namespace Loop
   {
      /// Break the entire iteration as a whole                               
      constexpr LoopControl Break    = LoopControl::Break;
      /// Continue to next element or function                                
      constexpr LoopControl Continue = LoopControl::Continue;
      /// Repeat the current element                                          
      constexpr LoopControl Repeat   = LoopControl::Repeat;
      /// Remove the current element                                          
      constexpr LoopControl Discard  = LoopControl::Discard;
      /// End this iterating function and jump immediately to the next        
      constexpr LoopControl NextLoop = LoopControl::NextLoop;
   }
}
