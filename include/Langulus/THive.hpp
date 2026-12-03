///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "Many.hpp"
#include "Annies/Components/IndexedCoverage-Stack.hpp"
#include "Annies/Components/Heap-Immovable.hpp"
#include <optional>


namespace Langulus::Annies::Inner
{
   template<CT::NotVoid T> requires (CT::NotHandle<T> and CT::NotReference<T>)
   using THiveBase = Com::Container<
      Com::State::Compressed<>,        // Toggle compression            
      Com::State::Encrypted<>,         // Toggle encrypted              
      Com::TypedStack<DMeta, T>,       // Type-constrained              
      Com::HeapImmovable<32, 2, HeapEntry<0, T*>>,
      Com::CountStack<>,               // Dynamically sized             
      Com::ReserveStack<>,             // Reserve kept as member        
      Com::IndexedCoverageStack<>,     // Indexed by coverage mask      
      Com::OwnershipStack<>,           // Allocation is referenced      
      EnableComponentIf<CT::Sparse<T> and not ::std::is_function_v<Deptr<T>>, Com::OwnershipDeepHeap<>>,
      Com::HashStack<>,                // Hash can be cached            
      Com::Deepening<Many>,            // Makes container deep          
      /*Com::Insertion<>,                // Allows insertion              
      Com::InsertionOperators<>,       // << and >> insertion           
      Com::Merging<>,                  // Allows merging                
      Com::MergingOperators<>,         // <<= and >>= merging           
      Com::Emplacement<>,*/              // Allows emplacement            
      Com::Assignment<>,               // Allows assignment             
      Com::Removal<>,                  // Allows clear/reset            
      Com::Conversion<>,               // Allows conversions            
      Com::Comparison<>,               // Allows comparisons            
      Com::IterationForEach<>,         // ForEach iteration             
      Com::IterationRange<>            // Ranged iteration              
   >;
}

namespace Langulus::Annies
{
   /// MARK: THive                                                            
   ///                                                                        
   ///   A statically-typed non-contiguous container of constant size, capable
   /// of reusing empty cells. Guarantees that elements _never_ move from     
   /// the memory location they were initially constructed in.                
   ///   @attention a hive can't be refer-constructed - only moved, copied or 
   ///      cloned.                                                           
   template<CT::NotVoid T> 
   struct THive : Inner::THiveBase<T> {
      using CTTI_ReflectAs = THive;
      using CTTI_Hive      = Yup;
      using CTTI_POD       = No; //TODO could be, when we implement SVO
      using Base           = Inner::THiveBase<T>;

      /// Iterator that chains the local iterators of each immovable page.
      template<bool REVERSE, bool CONST>
      struct HiveIterator {
         using CTTI_Iterator = Yup;
         using Hive = Tif<CONST, THive const, THive>;
         using Page = Tif<CONST, Base const, Base>;
         using LocalRange = IterateDefault<REVERSE, Page>;
         using LocalIterator = typename LocalRange::Iterator;
         using difference_type = ::std::ptrdiff_t;
         using iterator_category = ::std::bidirectional_iterator_tag;
         using value_type = typename LocalIterator::value_type;
         using reference = typename LocalIterator::reference;

         Hive* mRoot = nullptr;
         Hive* mPage = nullptr;
         ::std::optional<LocalIterator> mCurrent;
         ::std::optional<LocalIterator> mLocalBegin;
         ::std::optional<LocalIterator> mLocalEnd;
         bool mIsEnd = true;

         HiveIterator() noexcept = default;

         HiveIterator(Hive* root, bool end) noexcept
            : mRoot {root} {
            if (end or not root or root->IsEmpty())
               return;

            auto page = root;
            if constexpr (REVERSE) {
               while (auto next = NextPage(page))
                  page = next;
            }

            while (page and not PageCount(*page))
               page = StepInDirection(page);

            if (page)
               SetPage(page, false);
         }

         static size_t PageCount(Hive const& page) noexcept {
            return static_cast<Base const&>(page).GetCount();
         }

         static Hive* NextPage(Hive* page) noexcept {
            if (not page)
               return nullptr;
            auto* links = page->template GetPages<>();
            return links ? static_cast<Hive*>(links->next) : nullptr;
         }

         static Hive* PreviousPage(Hive* page) noexcept {
            if (not page)
               return nullptr;
            auto* links = page->template GetPages<>();
            return links ? static_cast<Hive*>(links->prev) : nullptr;
         }

         static Hive* StepInDirection(Hive* page) noexcept {
            if constexpr (REVERSE)
               return PreviousPage(page);
            else
               return NextPage(page);
         }

         static Hive* StepOppositeDirection(Hive* page) noexcept {
            if constexpr (REVERSE)
               return NextPage(page);
            else
               return PreviousPage(page);
         }

         void SetPage(Hive* page, bool atLocalEnd) {
            mPage = page;
            Page& pageView = static_cast<Page&>(*page);
            LocalRange range {pageView};
            mCurrent.emplace(atLocalEnd ? range.end() : range.begin());
            mLocalBegin.emplace(range.begin());
            mLocalEnd.emplace(range.end());
            mIsEnd = false;
         }

         void SetEnd() noexcept {
            mPage = nullptr;
            mCurrent.reset();
            mLocalBegin.reset();
            mLocalEnd.reset();
            mIsEnd = true;
         }

         void MoveToNextPage() {
            auto page = StepInDirection(mPage);
            while (page and not PageCount(*page))
               page = StepInDirection(page);

            if (page)
               SetPage(page, false);
            else
               SetEnd();
         }

         decltype(auto) operator * () const noexcept {
            return **mCurrent;
         }

         decltype(auto) operator -> () const noexcept {
            return mCurrent->operator->();
         }

         HiveIterator& operator ++ () {
            LglsAssumeDev(not mIsEnd, "Can't increment an invalid iterator");
            ++*mCurrent;
            if (*mCurrent == *mLocalEnd)
               MoveToNextPage();
            return *this;
         }

         HiveIterator operator ++ (int) {
            auto previous = *this;
            ++*this;
            return previous;
         }

         HiveIterator& operator -- () {
            if (mIsEnd) {
               auto page = mRoot;
               if constexpr (not REVERSE) {
                  while (auto next = NextPage(page))
                     page = next;
               }

               while (page and not PageCount(*page))
                  page = StepOppositeDirection(page);

               LglsAssumeDev(page, "Can't decrement an empty hive iterator");
               SetPage(page, true);
               *mCurrent = (*mCurrent)--;
               return *this;
            }

            if (*mCurrent == *mLocalBegin) {
               auto page = StepOppositeDirection(mPage);
               while (page and not PageCount(*page))
                  page = StepOppositeDirection(page);

               LglsAssumeDev(page, "Can't decrement before the first hive element");
               SetPage(page, true);
            }

            *mCurrent = (*mCurrent)--;
            return *this;
         }

         HiveIterator operator -- (int) {
            auto previous = *this;
            --*this;
            return previous;
         }

         bool operator == (HiveIterator const& other) const {
            if (mRoot != other.mRoot)
               return false;
            if (mIsEnd or other.mIsEnd)
               return mIsEnd == other.mIsEnd;
            return mPage == other.mPage and *mCurrent == *other.mCurrent;
         }
      };

      /// The count and reserve include all linked pages.
      constexpr size_t GetCount() const noexcept {
         size_t count = static_cast<Base const&>(*this).GetCount();
         if (not static_cast<Base const&>(*this).GetReserved())
            return count;

         auto* links = this->template GetPages<>();
         while (links and links->next) {
            auto const* page = static_cast<THive const*>(links->next);
            count += static_cast<Base const&>(*page).GetCount();
            links = page->template GetPages<>();
         }
         return count;
      }

      constexpr size_t GetReserved() const noexcept {
         size_t reserved = static_cast<Base const&>(*this).GetReserved();
         if (not reserved)
            return reserved;

         auto* links = this->template GetPages<>();
         while (links and links->next) {
            auto const* page = static_cast<THive const*>(links->next);
            reserved += static_cast<Base const&>(*page).GetReserved();
            links = page->template GetPages<>();
         }
         return reserved;
      }

      constexpr bool IsEmpty() const noexcept {
         return GetCount() == 0;
      }

      explicit constexpr operator bool() const noexcept {
         return not IsEmpty();
      }

      template<CT::Container C>
      constexpr auto begin(this C&& self) noexcept {
         constexpr bool IsConst = not CT::Mutable<C>;
         return HiveIterator<false, IsConst> {&self, false};
      }

      template<CT::Container C>
      constexpr auto end(this C&& self) noexcept {
         constexpr bool IsConst = not CT::Mutable<C>;
         return HiveIterator<false, IsConst> {&self, true};
      }

      template<CT::Container C>
      constexpr auto rbegin(this C&& self) noexcept {
         constexpr bool IsConst = not CT::Mutable<C>;
         return HiveIterator<true, IsConst> {&self, false};
      }

      template<CT::Container C>
      constexpr auto rend(this C&& self) noexcept {
         constexpr bool IsConst = not CT::Mutable<C>;
         return HiveIterator<true, IsConst> {&self, true};
      }

      constexpr THive() noexcept {
         this->ConstructDefault();
      }
      constexpr THive(THive const& other) = delete; /*{ //Hives can't be referenced, only moved/copied/cloned
         this->Absorb(Refer(other));
      }*/
      constexpr THive(THive&& other) noexcept {
         this->Absorb(Move(other));
      }
      constexpr ~THive() noexcept {
         this->Destroy();
      }

      /// @attention sensitive to whether you forward && due to IntentOfT     
      template<class A1, class...AN>
      static consteval bool ConstructibleWith() {
         if constexpr      (sizeof...(AN) == 0 and CT::Copied<A1> and Same<THive, Deint<A1>>)
            return CT::ReferConstructible<T>;
         else if constexpr (sizeof...(AN) == 0 and CT::Cloned<A1> and Same<THive, Deint<A1>>)
            return CT::CloneConstructible<T>;
         else if constexpr (sizeof...(AN) == 0 and (CT::Moved<IntentOfT<A1>> or CT::Abandoned<Deref<A1>>) and Same<THive, Deint<A1>>)
            return CT::AbandonConstructible<T>;
         else
            return not Same<THive, Deint<A1>>;
      }
      
      /// Construction that either absorbs the provided containers, or        
      /// emplaces all A in the container                                     
      template<Disambiguate A1, class...AN> requires (ConstructibleWith<A1&&, AN&&...>())
      constexpr THive(A1&& a1, AN&&...an) {
         if constexpr (sizeof...(AN) == 0 and Same<Deint<A1>, THive> and not CT::BoundedArray<A1>)
            this->Absorb(LglsFwd(a1));
         else {
            this->ConstructDefault();
            this->Emplace(LglsFwd(a1));
           (this->Emplace(LglsFwd(an)), ...);
         }
      }
      
      /// Construction that absorbs the provided container                    
      template<class A1, class...AN> requires (ConstructibleWith<A1&&, AN&&...>())
      constexpr THive(Inner::Absorb, A1&& a1, AN&&...an) {
         if constexpr (sizeof...(AN) == 0 and Same<Deint<A1>, THive> and not CT::BoundedArray<A1>)
            this->Absorb(LglsFwd(a1));
         else {
            this->ConstructDefault();
            this->Concat(LglsFwd(a1), LglsFwd(an)...);
         }
      }
      
      /// Construction that emplaces all arguments inside                     
      template<class A1, class...AN>
      constexpr THive(Inner::Piecewise, A1&& a1, AN&&...an) {
         this->ConstructDefault();
         this->Emplace(LglsFwd(a1));
        (this->Emplace(LglsFwd(an)), ...);
      }

      /// Assignment                                                          
      constexpr THive& operator = (THive const& other) = delete; /*{
         return this->AssignAbsorb(Refer(other));
      }*/
      constexpr THive& operator = (THive&& other) noexcept {
         return this->AssignAbsorb(Move(other));
      }

      template<class A> requires (ConstructibleWith<A&&>())
      constexpr THive& operator = (A&& argument) {
         if constexpr (Same<Deint<A>, THive> and not CT::BoundedArray<A>)
            return this->AssignAbsorb(LglsFwd(argument));
         else
            return this->Assign(LglsFwd(argument));
      }
      
      using Com::Comparison<>::operator <=>;
      using Com::Comparison<>::operator ==;
      
      /// Emplaces an element of T at a free spot in the hive.                
      /// There's a strong guarantee that no elements will move.              
      ///   @param arguments... constructor arguments for T                   
      ///   @return a handle to the newly emplaced element                    
      auto Emplace(auto&&...arguments) -> THandle<T&> {
         if (this->GetCount() == this->GetReserved())
            this->AllocateMore(this->GetReserved() + 1);

         return this->TableEmplace(LglsFwd(arguments)...);
      }
   };

   /// MARK: CTAD                                                             
   template<CT::NotVoid T>
   THive(T&&) -> THive<Decvq<Deref<Deint<T>>>>;

   template<CT::NotVoid T>
   THive(Inner::Absorb, T&&) -> THive<TypeOf<T>>;

   template<CT::NotVoid T>
   THive(Inner::Piecewise, T&&) -> THive<Decvq<Deref<Deint<T>>>>;
}