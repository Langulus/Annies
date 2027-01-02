// SPDX-License-Identifier: GPL-3.0-or-later
#include <Langulus/CAPI/Annies.h>
#include <Langulus/Many.hpp>
#include <Langulus/TVerbCore.hpp>
#include <Langulus/Annies/Functional/Compare.hpp>
#include <Langulus/Annies/Functional/Insert.hpp>
#include <exception>
#include <functional>

using namespace Langulus;

namespace
{
   DMeta AppendType(const Many& target, const LangulusRTTIType* type) {
      const DMeta meta {reinterpret_cast<RTTI::DefinitionData const*>(type)};
      if (not meta.GetSize() or not meta.IsDense() or meta.IsAbstract() or meta.IsConstant()) {
         Logger::Error("Cannot append this reflected type from C: ", meta);
         return {};
      }
      if (target.IsTyped() and not target.GetType().IsExact(meta)) {
         Logger::Error("C append expected ", target.GetType(), ", got ", meta);
         return {};
      }
      return meta;
   }

   auto AsTypeHandle(DMeta type) noexcept -> const LangulusRTTIType* {
      return reinterpret_cast<const LangulusRTTIType*>(type.GetDefinition());
   }

   Verb const* FromVerbHandle(const LangulusVerb* verb, const char* function) {
      if (not verb)
         Logger::Error(function, " requires a verb");
      return reinterpret_cast<Verb const*>(verb);
   }
}

const LangulusRTTIType* LangulusTypeMany() try {
   return AsTypeHandle(MetaDataOf<Many>());
}
catch (const Exception&) {
   Logger::Error("Could not reflect the C Many type");
   return nullptr;
}
catch (const std::exception& e) {
   Logger::Error("Could not reflect the C Many type: ", e.what());
   return nullptr;
}

LangulusMany* LangulusManyCreate() try {
   return reinterpret_cast<LangulusMany*>(new Many);
}
catch (const std::bad_alloc& e) {
   Logger::Error("Could not create a C Many: ", e.what());
   return nullptr;
}

void LangulusManyDestroy(LangulusMany* many) {
   delete reinterpret_cast<Many*>(many);
}

bool LangulusManyClear(LangulusMany* many) try {
   if (not many) {
      Logger::Error("LangulusManyClear requires a container");
      return false;
   }
   reinterpret_cast<Many*>(many)->Clear();
   return true;
}
catch (const Exception&) {
   Logger::Error("Could not clear a C Many");
   return false;
}
catch (const std::exception& e) {
   Logger::Error("Could not clear a C Many: ", e.what());
   return false;
}

size_t LangulusManyCount(const LangulusMany* many) {
   if (not many) {
      Logger::Error("LangulusManyCount requires a container");
      return 0;
   }
   return reinterpret_cast<Many const*>(many)->GetCount();
}

const LangulusRTTIType* LangulusManyType(const LangulusMany* many) {
   if (not many) {
      Logger::Error("LangulusManyType requires a container");
      return nullptr;
   }
   return AsTypeHandle(reinterpret_cast<Many const*>(many)->GetType());
}

bool LangulusManyAppend(LangulusMany* many, const LangulusRTTIType* type, const void* value) try {
   if (not many or not type or not value) {
      Logger::Error("LangulusManyAppend requires a container, a type and a value");
      return false;
   }
   auto& target = *reinterpret_cast<Many*>(many);
   const auto meta = AppendType(target, type);
   if (not meta)
      return false;
   if (not meta.IsPOD() and not meta.GetReferConstructor()) {
      Logger::Error("C append requires a reflected copy operation: ", meta);
      return false;
   }

   const Many view {Absorb, RTTI::Block {const_cast<void*>(value), meta, 1}};
   const std::less<const void*> before;
   if (target.GetCount() and not before(value, target.GetRaw()) and before(value, target.GetRawEnd())) {
      // Appending can relocate storage, so copy a value borrowed from this container first.
      Many copy;
      copy.Concat(view);
      return target.Concat(copy) == 1;
   }
   return target.Concat(view) == 1;
}
catch (const Exception&) {
   Logger::Error("Could not append a value to a C Many");
   return false;
}
catch (const std::exception& e) {
   Logger::Error("Could not append a value to a C Many: ", e.what());
   return false;
}

bool LangulusManyAppendDefault(LangulusMany* many, const LangulusRTTIType* type) try {
   if (not many or not type) {
      Logger::Error("LangulusManyAppendDefault requires a container and a type");
      return false;
   }
   auto& target = *reinterpret_cast<Many*>(many);
   const auto meta = AppendType(target, type);
   if (not meta)
      return false;
   if (not meta.GetDefaultConstructor() and not meta.IsNullable()) {
      Logger::Error("C append requires a reflected default constructor: ", meta);
      return false;
   }
   if (not target.IsTyped())
      target.SetType(meta);
   if (target.IsDisowned() or target.GetUses() > 1)
      target = Many {Absorb, Copy(target)};
   return target.InsertDefault() == 1;
}
catch (const Exception&) {
   Logger::Error("Could not append a default value to a C Many");
   return false;
}
catch (const std::exception& e) {
   Logger::Error("Could not append a default value to a C Many: ", e.what());
   return false;
}

bool LangulusManyEqual(const LangulusMany* lhs, const LangulusMany* rhs, bool* result) try {
   if (not lhs or not rhs or not result) {
      Logger::Error("LangulusManyEqual requires two containers and a result");
      return false;
   }
   const auto& left = *reinterpret_cast<Many const*>(lhs);
   const auto& right = *reinterpret_cast<Many const*>(rhs);
   const auto count = left.GetCount();
   const auto type = left.GetType();
   if (count != right.GetCount() or (count and not type.IsExact(right.GetType()))) {
      *result = false;
      return true;
   }
   if (not count or lhs == rhs) {
      *result = true;
      return true;
   }
   if (not type.GetComparerEqual()) {
      Logger::Error("C equality requires a reflected equality operation: ", type);
      return false;
   }
   *result = left == right;
   return true;
}
catch (const Exception&) {
   Logger::Error("Could not compare C Many containers");
   return false;
}
catch (const std::exception& e) {
   Logger::Error("Could not compare C Many containers: ", e.what());
   return false;
}

bool LangulusManyHash(const LangulusMany* many, LangulusHash* result) try {
   if (not many or not result) {
      Logger::Error("LangulusManyHash requires a container and a result");
      return false;
   }
   const auto& source = *reinterpret_cast<Many const*>(many);
   const auto count = source.GetCount();
   const auto type = source.GetType();
   if (count and not type.GetHasher()) {
      Logger::Error("C hashing requires a reflected hash operation: ", type);
      return false;
   }
   *result = source.GetHash().value;
   return true;
}
catch (const Exception&) {
   Logger::Error("Could not hash a C Many");
   return false;
}
catch (const std::exception& e) {
   Logger::Error("Could not hash a C Many: ", e.what());
   return false;
}

const void* LangulusManyAt(const LangulusMany* many, size_t index) {
   if (not many) {
      Logger::Error("LangulusManyAt requires a container");
      return nullptr;
   }
   const auto& source = *reinterpret_cast<Many const*>(many);
   if (index >= source.GetCount()) {
      Logger::Error("LangulusManyAt index out of bounds: ", index);
      return nullptr;
   }
   return (source.GetHandle() + index).GetRaw();
}

const LangulusVerb* LangulusManyVerbAt(const LangulusMany* many, size_t index) try {
   if (not many) {
      Logger::Error("LangulusManyVerbAt requires a container");
      return nullptr;
   }
   const auto& source = *reinterpret_cast<Many const*>(many);
   if (index >= source.GetCount() or not source.GetType().IsExact(MetaDataOf<Verb>()))
      return nullptr;
   return reinterpret_cast<const LangulusVerb*>(&source.AsAt<Verb>(index));
}
catch (const Exception&) {
   Logger::Error("Could not access verb in C Many");
   return nullptr;
}
catch (const std::exception& e) {
   Logger::Error("Could not access verb in C Many: ", e.what());
   return nullptr;
}

const LangulusRTTIVerb* LangulusVerbGetDefinition(const LangulusVerb* verb) {
   const auto* source = FromVerbHandle(verb, __func__);
   return source ? reinterpret_cast<const LangulusRTTIVerb*>(source->GetVerb().GetDefinition()) : nullptr;
}

bool LangulusVerbGetCharge(const LangulusVerb* verb, LangulusVerbCharge* charge) {
   if (not charge) {
      Logger::Error("LangulusVerbGetCharge requires a charge destination");
      return false;
   }
   const auto* source = FromVerbHandle(verb, __func__);
   if (not source)
      return false;
   const auto& native = source->GetCharge();
   *charge = {
      static_cast<double>(native.mass), static_cast<double>(native.rate),
      static_cast<double>(native.time), static_cast<double>(native.precedence)
   };
   return true;
}

bool LangulusVerbIsDone(const LangulusVerb* verb) {
   const auto* source = FromVerbHandle(verb, __func__);
   return source and source->IsDone();
}

bool LangulusVerbDone(LangulusVerb* verb) {
   if (not verb) {
      Logger::Error("LangulusVerbDone requires a mutable verb");
      return false;
   }
   reinterpret_cast<Verb*>(verb)->Done();
   return true;
}

const LangulusMany* LangulusVerbGetContext(const LangulusVerb* verb) {
   const auto* source = FromVerbHandle(verb, __func__);
   return source ? reinterpret_cast<const LangulusMany*>(&source->GetLHS()) : nullptr;
}

const LangulusMany* LangulusVerbGetOutput(const LangulusVerb* verb) {
   const auto* source = FromVerbHandle(verb, __func__);
   return source ? reinterpret_cast<const LangulusMany*>(&source->GetOutput()) : nullptr;
}

bool LangulusVerbSetOutput(LangulusVerb* verb, const LangulusMany* source) try {
   if (not verb or not source) {
      Logger::Error("LangulusVerbSetOutput requires a mutable verb and an output container");
      return false;
   }
   auto& target = reinterpret_cast<Verb*>(verb)->GetOutput();
   const auto& value = *reinterpret_cast<const Many*>(source);
   if (&target != &value)
      target = value;
   return true;
}
catch (const Exception&) {
   Logger::Error("Could not set the C verb output");
   return false;
}
catch (const std::exception& e) {
   Logger::Error("Could not set the C verb output: ", e.what());
   return false;
}

bool LangulusVerbGetArguments(const LangulusVerb* verb, LangulusMany* destination) {
   if (not destination) {
      Logger::Error("LangulusVerbGetArguments requires a destination container");
      return false;
   }
   const auto* source = FromVerbHandle(verb, __func__);
   if (not source)
      return false;
   *reinterpret_cast<Many*>(destination) = source->GetRHS();
   return true;
}
