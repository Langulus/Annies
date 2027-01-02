# Annies container catalogue

Include the header in the table when you need to construct or use a container.
[`<Langulus/Annies/Catalogue.hpp>`](./Annies/Catalogue.hpp) provides forward
declarations and aliases when you only need pointers or references. The types
live in `Langulus::Annies`; commonly used names such as `Many`, `TMap`, and
`Ref` are also available directly in `Langulus`.

## Values and sequences

| Container | Header | Use it for |
| --- | --- | --- |
| `Any` | [`<Langulus/Any.hpp>`](./Any.hpp) | One element whose type is determined at runtime. |
| `TAny<T>` | [`<Langulus/TAny.hpp>`](./TAny.hpp) | One element of a compile-time type; the typed counterpart to `Any`. |
| `Many` | [`<Langulus/Many.hpp>`](./Many.hpp) | A variable-length, type-erased contiguous sequence. It can also represent heterogeneous data as nested groups. |
| `TMany<T>` | [`<Langulus/TMany.hpp>`](./TMany.hpp) | A variable-length contiguous sequence of `T`; the typed counterpart to `Many`. |
| `Bytes` | [`<Langulus/Bytes.hpp>`](./Bytes.hpp) | A variable-length contiguous buffer of raw bytes. |
| `Text` | [`<Langulus/Text.hpp>`](./Text.hpp) | A variable-length `char` string, null-terminated when nonempty. |
| `Path` | [`<Langulus/Path.hpp>`](./Path.hpp) | A `Text` specialization for slash-separated paths, with joining and filename, directory, and extension extraction. |
| `TSlots<T>` | [`<Langulus/TSlots.hpp>`](./TSlots.hpp) | Typed storage that tracks occupied slots and reuses holes. The backing storage can move. |
| `THive<T>` | [`<Langulus/THive.hpp>`](./THive.hpp) | Typed, paged slot storage that reuses holes without moving existing elements. |

## Pairs and associative containers

| Type-erased | Statically typed | Use it for |
| --- | --- | --- |
| [`Pair`](./Pair.hpp) | [`TPair<K, V>`](./TPair.hpp) | A single key and value. `TPair` can also hold references; in that case it uses inline storage and is not layout-compatible with `Pair`. |
| [`Map`](./Map.hpp) | [`TMap<K, V>`](./TMap.hpp) | Hash-indexed key/value entries. Keys cannot be changed in place; values can. |
| [`Set`](./Set.hpp) | [`TSet<T>`](./TSet.hpp) | Hash-indexed unique elements. Elements cannot be changed in place. |
| [`Table`](./Table.hpp) | [`TTable<T>`](./TTable.hpp) | Single-column hash-indexed tables designed for duplicate entries. The current `Merge` interface skips duplicates. |

The map and set headers also expose the sorting-state variants from
[`Catalogue.hpp`](./Annies/Catalogue.hpp):

| Sorting state | Maps | Sets |
| --- | --- | --- |
| Runtime-selectable | `Map`, `TMap<K, V>` | `Set`, `TSet<T>` |
| Statically enabled | `MapSorted`, `TMapSorted<K, V>` | `SetSorted`, `TSetSorted<T>` |
| Statically disabled | `MapUnsorted`, `TMapUnsorted<K, V>` | `SetUnsorted`, `TSetUnsorted<T>` |

These names select the `StateValue` of the sorting component. The containers
are hash-indexed; the `Sorted` aliases do not imply a tree-based container
or a sorted iteration guarantee.

## Ownership and references

| Container | Header | Use it for |
| --- | --- | --- |
| `TOwn<T, Tags...>`, `Own<T, Tags...>` | [`<Langulus/TOwn.hpp>`](./TOwn.hpp) | One inline value or pointer, initialized to `T{}` by default. Moving resets the source to `T{}`; `Reset()` does the same without releasing native resources. `GetValue()` accesses the slot without adding const to a pointee. Use a raw value when trivial copyability is required. |
| `TRef<P, Tags...>`, `Ref<T>` | [`<Langulus/TRef.hpp>`](./TRef.hpp) | A typed shared reference using Langulus managed memory. `Ref<T>` is shorthand for `TRef<T*>`. |
| `TPin<T, Tags...>`, `Pin<T, Tags...>` | [`<Langulus/TPin.hpp>`](./TPin.hpp) | An inline value or shared reference with a pin flag that can suppress reassignment. |

## Descriptors and executable data

| Container | Header | Use it for |
| --- | --- | --- |
| `TTag<TagType>`, `Tag` | [`<Langulus/TTag.hpp>`](./TTag.hpp) | A type-erased payload labeled with a compile-time tag, or a runtime tag with `Tag` (`TTag<void>`). |
| `Recipe` | [`<Langulus/Recipe.hpp>`](./Recipe.hpp) | Creation instructions: a target type, a descriptor payload, and a charge. |
| `Neat` | [`<Langulus/Neat.hpp>`](./Neat.hpp) | A normalized descriptor that groups tags, recipes, and other data for comparison and lookup. |
| `TVerb<VerbType>`, `Verb` | [`<Langulus/TVerbCore.hpp>`](./TVerbCore.hpp) | A call descriptor with arguments, context, output, and charge. `Verb` is `TVerb<void>` and selects the verb at runtime. Include [`<Langulus/TVerb.hpp>`](./TVerb.hpp) for text serialization or `GetOperatorToken`. |

## Element handles and supporting types

| Type | Header | Role |
| --- | --- | --- |
| `Handle`, `HandleMut` | [`<Langulus/Handle.hpp>`](./Handle.hpp) | Immutable and mutable type-erased handles to picked elements, carrying ownership information. |
| `HandleDisowned`, `HandleDisownedMut` | [`<Langulus/Handle.hpp>`](./Handle.hpp) | Immutable and mutable type-erased handles without ownership. |
| `THandle<T>` | [`<Langulus/Handle.hpp>`](./Handle.hpp) | A typed handle: references pick an element in a container; non-reference types store a local element. |
| `THandleEmergent<T>`, `THandleDisowned<T>` | [`<Langulus/Handle.hpp>`](./Handle.hpp) | Typed reference handles that derive ownership information on demand or omit ownership, respectively. |
| `THandlePair<H1, H2>` | [`<Langulus/HandlePair.hpp>`](./HandlePair.hpp) | A pair of element handles, as used for `Pair` values and map entries. |
| `Edit<C>` | [`<Langulus/Edit.hpp>`](./Edit.hpp) | An editor that tracks a selection and applies changes to an existing contiguous container. |
| `Component::Container<Components...>` | [`<Langulus/Annies/Container.hpp>`](./Annies/Container.hpp) | The composition template for defining a container from storage, indexing, ownership, and other components. |

The typed handle variants are available when forced type erasure is disabled.