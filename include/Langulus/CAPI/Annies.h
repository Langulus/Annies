/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef LANGULUS_CAPI_ANNIES_H
#define LANGULUS_CAPI_ANNIES_H

#include <stdbool.h>
#include <Langulus/CAPI/RTTI.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct LangulusMany LangulusMany;
typedef struct LangulusVerb LangulusVerb;

/* Get the reflected container type, not the type of its elements. Use it
   to bind a verb callback to the entire integrated context. */
LANGULUS_CAPI const LangulusRTTIType* LangulusTypeMany(void);

/* Create an empty container. Destroy it with LangulusManyDestroy. */
LANGULUS_CAPI LangulusMany* LangulusManyCreate(void);
LANGULUS_CAPI void LangulusManyDestroy(LangulusMany* many);

/* Clear the elements while retaining their type. */
LANGULUS_CAPI bool LangulusManyClear(LangulusMany* many);
LANGULUS_CAPI size_t LangulusManyCount(const LangulusMany* many);
LANGULUS_CAPI const LangulusRTTIType* LangulusManyType(const LangulusMany* many);

/* Append one value of a reflected dense type (a C-registered plain value or
   a value with reflected reference construction). value must point to a valid object
   of that type, not just a buffer of the same size. The first append sets
   the container type; subsequent appends must match it. */
LANGULUS_CAPI bool LangulusManyAppend(LangulusMany* many, const LangulusRTTIType* type, const void* value);

/* Append a default value of a reflected type with a default constructor. */
LANGULUS_CAPI bool LangulusManyAppendDefault(LangulusMany* many, const LangulusRTTIType* type);

/* Return false on error (for example when the element type lacks the required
   operation). The result is written only on success. Both functions use
   the type's reflected callbacks. */
LANGULUS_CAPI bool LangulusManyEqual(const LangulusMany* lhs, const LangulusMany* rhs, bool* result);
LANGULUS_CAPI bool LangulusManyHash(const LangulusMany* many, LangulusHash* result);

/* Borrow a top-level element, valid until the container is modified or
   destroyed. Returns NULL for an out-of-bounds index. */
LANGULUS_CAPI const void* LangulusManyAt(const LangulusMany* many, size_t index);

/* Borrow a top-level dense verb. Returns NULL for other element types or an
   out-of-bounds index. The handle is valid until the container is modified
   or destroyed; do not free it. This does not execute the verb. */
LANGULUS_CAPI const LangulusVerb* LangulusManyVerbAt(const LangulusMany* many, size_t index);

typedef struct LangulusVerbCharge {
   double mass;
   double rate;
   double time;
   double precedence;
} LangulusVerbCharge;

/* Inspect the verb instance without executing it. The definition is shared
   RTTI metadata; it is distinct from the instance's charge and state. */
LANGULUS_CAPI const LangulusRTTIVerb* LangulusVerbGetDefinition(const LangulusVerb* verb);
LANGULUS_CAPI bool LangulusVerbGetCharge(const LangulusVerb* verb, LangulusVerbCharge* charge);
LANGULUS_CAPI bool LangulusVerbIsDone(const LangulusVerb* verb);

/* Mark a mutable verb done, including when it has no output. */
LANGULUS_CAPI bool LangulusVerbDone(LangulusVerb* verb);

/* Borrow the context and current output, which may be empty. Do not free
   these handles. Like the verb handle, they must not be kept across
   modifications to the parent container or execution of the verb. */
LANGULUS_CAPI const LangulusMany* LangulusVerbGetContext(const LangulusVerb* verb);
LANGULUS_CAPI const LangulusMany* LangulusVerbGetOutput(const LangulusVerb* verb);

/* Replace the output of a mutable verb, retaining the contents of source
   with native Annies reference semantics. The caller still owns source.
   This does not mark the verb done. */
LANGULUS_CAPI bool LangulusVerbSetOutput(LangulusVerb* verb, const LangulusMany* source);

/* On success, replaces destination with a Many that retains the arguments
   using native Annies reference semantics, not a deep copy. The caller owns
   destination; it may outlive the verb. Returns false on error without
   changing destination. */
LANGULUS_CAPI bool LangulusVerbGetArguments(const LangulusVerb* verb, LangulusMany* destination);

#ifdef __cplusplus
}
#endif

#endif
