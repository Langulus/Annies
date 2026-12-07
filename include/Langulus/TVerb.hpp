///                                                                           
/// Langulus::Annies                                                          
/// Copyright (c) 2012 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "Many.hpp"
#include "Text.hpp"
#include "TVerbCore.hpp"


namespace Langulus::Annies
{
   template<class V>
   auto TVerb<V>::GetOperatorToken(bool& tokenized) const -> Text {
         const auto v = this->GetVerb();
         const auto c = this->GetCharge();
         Text out;
         if (not v) {
            // An invalid verb is always written as token               
            out += RTTI::DefinitionVerb::InvalidName;
            tokenized = true;
            return out.Lowercase();
         }

         LglsAssumeDev(not v.GetPositiveName().empty(), "Invalid verb token");

         // A valid verb is written either as token, or as operator     
         if (c.mass < 0) {
            if (not v.GetNegativeOperator().empty() and not (-c).IsCharged()) {
               // Write as operator                                     
               out += v.GetNegativeOperator();
            }
            else if (not v.GetNegativeName().empty()) {
               // Write as token                                        
               out += v.GetNegativeName();
               out += -c;
               tokenized = true;
            }
            else {
               // Write as token                                        
               out += v.GetPositiveName();
               out += c;
               tokenized = true;
            }
         }
         else {
            if (not c.IsCharged()) {
               if (not v.GetPositiveOperator().empty()) {
                  // Write as operator                                  
                  out += v.GetPositiveOperator();
               }
               else {
                  out += v.GetPositiveName();
                  tokenized = true;
               }
            }
            else {
               // Write as token & charge                               
               out += v.GetPositiveName();
               out += c;
               tokenized = true;
            }
         }

         return out;//.Lowercase(); //TODO guarantee it is lowercased at compile-time
      }
}

#ifdef LANGULUS_TEXT_INCLUDED
namespace Langulus::CTTI
{
   /// Rule for serializing verbs to Text.                                    
   template<CT::Executable V>
   struct SerializationRule<Annies::Text, V> {
      using S = Serializer<Annies::Text>;
      using Context = typename S::Context;

      static void Serialize(ConstAll<V&> may_be_sparse, Annies::Text& out, Context* context) {
         auto& verb = DenseCast(may_be_sparse);
         auto& output = verb.GetOutput();
         if (verb.IsDone() and output) {
            // If verb has been executed with output, just dump the     
            // output                                                   
            Langulus::Serialize(output, out, context);
            return;
         }

         // If reached, then verb hasn't been executed yet.             
         // Let's check if there's a source in which verb is executed.  
         auto& source = verb.GetLHS();
         if (source.IsValid()) {
            S::BeginScope(source, out, context);
            Langulus::Serialize(source, out, context);
            S::EndScope(source, out, context);
         }

         // After the source, we decide whether to write verb token or  
         // verb operator, depending on the verb definition, state and  
         // charge                                                      
         bool writtenAsToken = false;
         const auto token = verb.GetOperatorToken(writtenAsToken);
         if (writtenAsToken and source.IsValid())
            out += ' ';
         out += token;

         // Now it's time to take care of the arguments                 
         auto argument = verb.GetRHS();
         if (not argument.IsValid())
            return;
         
         if (not S::BeginScope(argument, out, context) and writtenAsToken)
            out += ' ';
         Langulus::Serialize(argument, out, context);
         S::EndScope(argument, out, context);
      }
   };
}
#endif