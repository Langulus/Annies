# Annies component catalogue

Annies containers are built by composing storage, metadata, indexing, and
operation components. This catalogue lists the public operations declared by
each component and identifies the built-in containers that compose it. For
container descriptions and include paths, see the
[container catalogue](../../README.md).

**How to read the tables:** "Used by" describes composition, not a promise
that every overload can be called. Check the linked declaration for the
receiver's concepts, constness, dimension (`SID`), and argument types. A
container can also hide or replace a component method with its own overload.
For example, `TMap` provides `Assign` without the `Assignment` component, and
`THive` provides its own `Emplace` and page-aware range methods. Overloads are
grouped by name; protected helpers and container-specific methods are not
enumerated.

| Group | Containers |
| --- | --- |
| Lists | `Many`, `TMany`, `Recipe`, `Tag` / `TTag`. `Recipe` and `TTag` extend the `Many` composition. |
| Verbs | `Verb` / `TVerb`. |
| Text and bytes | `Text`, `Path` (inherits `Text`), `Bytes`. |
| Maps, sets, tables | `Map` / `TMap`, `Set` / `TSet`, `Table` / `TTable`, including the sorting-state aliases where defined. |
| Pairs | `Pair` and `TPair`. `TPair` uses stack storage when either template argument is a reference; otherwise it uses heap storage. |
| Inline holders | `Own` / `TOwn`, `Ref` / `TRef`, `Pin` / `TPin`. `TPin` takes the `TOwn` or `TRef` base according to whether the payload is dense or sparse. |
| Handles | The single and paired element handles in the [handle composition table](#handle-composition). |

`Any` / `TAny`, `THive`, `TSlots`, and `Neat` are named individually in the
tables. "All" means these built-in container families and handles, not `Edit`
or types defined outside Annies.

## Storage, size, and ownership

| Component | Public methods | Used by |
| --- | --- | --- |
| [`Stack`](./Stack.hpp) | `GetRaw`, `GetRawVoid`, `GetRawAs`, `GetRawEnd`, `GetRawReserveEnd`, `GetDense`, `GetResolved`, `operator*`, `operator->`. | Inline holders, reference `TPair`, `Neat`'s subcontainers, local dense `THandle`, and dense dimensions of local `THandlePair`. |
| [`HeapReference`](./Heap-Reference.hpp) | `GetRaw`, `GetRawVoid`, `GetRawAs`, `GetRawEnd`, `GetRawReserveEnd`, `GetDense`, `GetResolved`, `GetHandleFromPointer`, `Owns`, `KeyAs`, `ValAs`, `operator*`, `operator->`. | Heap-backed containers via `HeapMovable` or `HeapImmovable`, and embedded handles directly. `GetDense` and `GetResolved` require contiguous storage; the dereference operators require linear indexing and a suitable stored pointer type. `KeyAs` and `ValAs` are declared for shared providers and forward to `As`. |
| [`HeapMovable`](./Heap-Movable.hpp) | Inherits `HeapReference`; the allocation and relocation methods it adds are protected. | `Any` / `TAny`, Lists, Verbs, Text and bytes, maps, sets, tables, heap-backed Pairs, `TSlots`, `THive` via `HeapImmovable`, local sparse `THandle`, and sparse dimensions of local `THandlePair`. |
| [`HeapImmovable`](./Heap-Immovable.hpp) | Inherits `HeapMovable`; also `ReleaseLinkedPages`, `ReparentLinkedPages`, `GetHandleFromPointer`, `Owns`. The pointer queries currently check only the current page. | `THive`. |
| [`Multiprovider`](./Multiprovider.hpp) | Routes `GetRaw`, `GetRawAs`, `GetRawEnd`, `GetRawReserveEnd`, `GetRawVoid`, `GetResolved`, and `GetDense` to the chosen provider. | Reference `TPair`, `Neat`, and `THandlePair`. |
| [`Multidimensional`](./Multidimensional.hpp) | No methods of its own; supplies the dimension list. | Maps, Pairs, and `THandlePair`. |
| [`CountStack`](./Count-Stack.hpp) | `GetCount`, `IsEmpty`, `operator bool`. | Lists, Verbs, Text and bytes, maps, sets, tables, `THive`, and `TSlots`. `THive` supplies its own page-aware count. |
| [`CountStatic`](./Count-Static.hpp) | `GetCount`, `IsEmpty`, `operator bool`. | `Any` / `TAny`, Pairs, inline holders, and handles. |
| [`CountHeap`](./Count-Heap.hpp) | `GetCount`, `IsEmpty`, `operator bool`. | Not selected by a built-in container. |
| [`ReserveStack`](./Reserve-Stack.hpp) | `GetReserved`, `Reserve`. Shrinking requires the appropriate allocator support. | Lists, Verbs, maps, sets, tables, `THive`, and `TSlots`. `THive` supplies its own page-aware reserve query. |
| [`ReserveEmergent`](./Reserve-Emergent.hpp) | `GetReserved`, `Reserve` (for containers that can hold multiple elements). | `Any` / `TAny`, Text and bytes, `Ref` and sparse `Pin`, local sparse `THandle`, and embedded dense `THandle` / `THandleEmergent`. Also a base of `ReserveStack`. |
| [`ReserveStatic`](./Reserve-Static.hpp) | `GetReserved`; no `Reserve`. | Pairs and `THandlePair`. |
| [`OwnershipEmergent`](./Ownership-Emergent.hpp) | `GetAllocation`, `GetUses`, `TakeOwnership`. `TakeOwnership` requires heap storage. Without managed memory, the emergent allocation query returns null. | Embedded dense `THandleEmergent`, dense dimensions of emergent `THandlePair`, and containers that inherit it via `OwnershipStack`. |
| [`OwnershipStack`](./Ownership-Stack.hpp) | `GetAllocation`, `TakeOwnership`; inherits `GetUses`. | `Any` / `TAny`, Lists, Verbs, Text and bytes, maps, sets, tables, heap-backed Pairs, `THive`, `TSlots`, embedded dense or local sparse `THandle`, dense dimensions of embedded typed `THandlePair`, and sparse dimensions of local `THandlePair`. |
| [`Multiown`](./Multiown.hpp) | Routes `GetAllocation`, `GetUses`, `TakeOwnership` to the chosen ownership component. | Typed `THandlePair` when at least one dimension enables shallow ownership. |
| [`OwnershipDeepEmergent`](./OwnershipDeep-Emergent.hpp) | No public ownership methods of its own; tracks individual elements through protected hooks. | `Ref` and sparse `Pin`, reference `TPair`, embedded sparse `THandleEmergent`, sparse dimensions of emergent `THandlePair`, and containers using `OwnershipDeepHeap` or `OwnershipDeepReference` by inheritance. |
| [`OwnershipDeepHeap`](./OwnershipDeep-Heap.hpp) | `GetEntries`, `GetEntriesAt`, `GetKeyEntries`, `GetValEntries`, `GetKeyEntriesAt`, `GetValEntriesAt`. | `Any` / `TAny`, Lists, Verbs, maps, sets, tables, heap-backed Pairs, `THive`, `TSlots`, local sparse `THandle`, and sparse dimensions of local `THandlePair`. Typed data containers enable this only for sparse, non-function element types; maps and pairs select it per dimension. |
| [`OwnershipDeepReference`](./OwnershipDeep-Reference.hpp) | `GetEntries`, `GetEntriesAt`, `GetKeyEntries`, `GetValEntries`, `GetKeyEntriesAt`, `GetValEntriesAt`. | Type-erased ownership-aware handles, embedded sparse `THandle`, and applicable dimensions in type-erased or embedded typed `THandlePair`. |
| [`MultiownDeep`](./Multiown-Deep.hpp) | Forwards `GetEntries`, `GetEntriesAt`, `GetKeyEntries`, `GetValEntries`, `GetKeyEntriesAt`, and `GetValEntriesAt` when the selected components supply those operations. | `TMap`, heap-backed `TPair`, and `THandlePair`, with enabled dimensions depending on the types and handle specialization. |
| [`DictionaryHeap`](./Dictionary-Heap.hpp) | `GetDictionary`. | `Bytes`. |

The multi-components pass through one enabled component and provide their
forwarding interface when two or more are enabled. A single sparse dimension
does not give a pair both key and value entry accessors: use the enabled
provider's `GetEntries<SID>()` where appropriate. The heap and reference
`GetEntriesAt` overloads require an indexed receiver; their direct key/value
shortcuts require a shared provider.

## Type, tag, verb, and hash metadata

| Component | Public methods | Used by |
| --- | --- | --- |
| [`TypedStack`](./Typed-Stack.hpp) | `GetType`, `GetStride`, `GetAlignment`, `GetName`, `GetBytesize`, `GetIndirections`, `IsTyped`, `Is`, `IsSame`, `IsExact`, `IsSparse`, `IsConstant`, `IsDeep`, `IsExecutable`, `CastsTo`, `AssertTypesAreAkin`, `AssertTypesAreExact`, `CheckIfTypesAreCompatible`, `SetType`, `AbsorbType`, `DeduceType`. Also inherits the [`Typed` state](#state-components). | `Any` / `TAny`, Lists, Verbs, sets, tables, `THive`, `TSlots`, each dimension of maps and heap-backed Pairs, and type-erased handles. |
| [`TypedStatic`](./Typed-Static.hpp) | The `TypedStack` method names above except `CastsTo`; also `IsTypeConstrained`, `EnableTypeConstrained`, and `DisableTypeConstrained`. The last two are no-ops for a static type. | Text and bytes, inline holders, typed single handles, and each dimension of reference `TPair` and typed `THandlePair`. |
| [`Multitype`](./Multitype.hpp) | Forwards the dimension-aware type methods listed [below](#multitype-methods). | Maps, Pairs, and `THandlePair`. |
| [`TaggedStack`](./Tagged-Stack.hpp) | `GetTag`, `GetTagName`, `IsTagged`, `IsTag`, `SetTag`, `AbsorbTag`; also inherits the [`Tagged` state](#state-components). | `Tag` / `TTag`. |
| [`TaggedStatic`](./Tagged-Static.hpp) | `GetTag`, `GetTagName`, `IsTagged`, `IsTag`, `SetTag`, `AbsorbTag`, `IsTagConstrained`, `EnableTagConstrained`, `DisableTagConstrained`. The toggles are no-ops. | Not selected by a built-in container. |
| [`VerbedStack`](./Verbed-Stack.hpp) | `GetVerb`, `GetVerbName`, `IsVerbed`, `IsVerb`, `SetVerb`, `AbsorbVerb`; also inherits the [`Verbed` state](#state-components). | Verbs. |
| [`ChargedStack`](./Charged-Stack.hpp) | `GetCharge`, `SetCharge`, `ResetCharge`, `ResetAllCharges`, `GetMass`, `SetMass`, `GetRate`, `SetRate`, `GetTime`, `SetTime`, `GetPrecedence`, `SetPrecedence`. | `Recipe` and Verbs. |
| [`HashEmergent`](./Hash-Emergent.hpp) | `GetHash`, `HashRecompute`. | `Any` / `TAny`, Pairs, `Neat`, and handles. Also a base of `HashStack` and `HashHeap`. |
| [`HashStack`](./Hash-Stack.hpp) | Cached `GetHash`, `ResetHash`; inherits `HashRecompute`. | Lists, Verbs, Text and bytes, tables, `THive`, and `TSlots`. |
| [`HashHeap`](./Hash-Heap.hpp) | Cached `GetHash`, `ResetHash`; inherits `HashRecompute`. | Maps and sets. |

### Multitype methods

The first column is the dimension-selecting method. The other columns are
the shortcuts for dimensions 0 and 1, provided by the forwarding
specialization. For example, `GetValType()` selects the same dimension as
`GetType<1>()`.

| By dimension | Key | Value |
| --- | --- | --- |
| `GetType` | `GetKeyType` | `GetValType` |
| `GetStride` | `GetKeyStride` | `GetValStride` |
| `GetAlignment` | `GetKeyAlignment` | `GetValAlignment` |
| `GetName` | `GetKeyName` | `GetValName` |
| `GetBytesize` | `GetKeyBytesize` | `GetValBytesize` |
| `GetIndirections` | `GetKeyIndirections` | `GetValIndirections` |
| `IsTyped` | `IsKeyTyped` | `IsValTyped` |
| `Is` | `IsKey` | `IsVal` |
| `IsSame` | `IsKeySame` | `IsValSame` |
| `IsExact` | `IsKeyExact` | `IsValExact` |
| `IsSparse` | `IsKeySparse` | `IsValSparse` |
| `IsConstant` | `IsKeyConstant` | `IsValConstant` |
| `IsDeep` | `IsKeyDeep` | `IsValDeep` |
| `IsExecutable` | `IsKeyExecutable` | `IsValExecutable` |
| `IsTypeConstrained` | `IsKeyTypeConstrained` | `IsValTypeConstrained` |
| `SetType` | `SetKeyType` | `SetValType` |

`Multitype` also declares `AssertTypesAreAkin`, `AssertTypesAreExact`,
`CheckIfTypesAreCompatible`, `AbsorbType`, and `DeduceType`.

## Indexing and iteration

| Component | Public methods | Used by |
| --- | --- | --- |
| [`IndexedCommon`](./Indexed-Common.hpp) | `operator[]` (single dimension), `GetAt`, `AsAt`, `GetResolvedAt`, `GetDenseAt`, `KeyAsAt`, `ValAsAt` (the last two need shared dimensions). | Inherited by the linear, coverage, and hashed indexing components below. A derived `operator[]` can hide the base subscript. |
| [`IndexedLinear`](./IndexedLinear.hpp) | Inherits `IndexedCommon`; adds `Select`, `LeftOf`, `RightOf`, `SwapContentsAt`, `GetFirstMostOccuring`. | Lists, Verbs, Text and bytes. |
| [`IndexedCommonHashed`](./Indexed-Common-Hashed.hpp) | Inherits `IndexedCommon`; adds key-based `operator[]` for statically typed multidimensional containers. On a mutable receiver it can insert a missing key with a default-constructed value. | Maps, sets, and tables via the hash index components. The key overload is for `TMap` when not type-erased; it is not the positional subscript of sets or tables. |
| [`IndexedHashHeap`](./IndexedHash-Heap.hpp) | Inherits `IndexedCommonHashed`; adds `IsSlotOccupied`, `GetHashTable`, `GetHashTableEnd`. | Maps and sets. |
| [`IndexedHashStack`](./IndexedHash-Stack.hpp) | Inherits `IndexedCommonHashed`; adds `IsSlotOccupied`, `GetHashTable`, `GetHashTableEnd`. | Tables. |
| [`IndexedCoverageStack`](./IndexedCoverage-Stack.hpp) | Inherits `IndexedCommon`; adds `IsSlotOccupied`, `GetCoverageTable`, `GetCoverageTableEnd`. | `THive` and `TSlots`. |
| [`IndexedComposite`](./IndexedComposite.hpp) | `GetCount`, `GetReserved`, `IsEmpty`, `operator bool`, `IsMissingDeep`, `IsExecutable`, `Reset`, `Clear`, `operator==`, `AsAt`, `operator[]`. | `Neat`, which also defines its own count, clear, and reset methods. |
| [`IterationForEach`](./Iteration-ForEach.hpp) | `ForEach`, `ForEachRev`. | Lists, Verbs, Text and bytes, maps, sets, tables, `THive`, `TSlots`, and `Neat`. |
| [`IterationRange`](./Iteration-Range.hpp) | `begin`, `end`, `rbegin`, `rend`. | Same containers as `IterationForEach`. `THive` supplies its own iterators that traverse linked pages. |
| [`IterationOperators`](./Iteration-Operators.hpp) | `operator+`, `operator-` (offset or handle difference), `operator+=`, `operator-=`, prefix/postfix `operator++` and `operator--`. These are unchecked cursor operations, not container insertion. | Embedded single handles and embedded `THandlePair`, not local typed handles or local typed pairs. |
| [`Deepening`](./Deepening.hpp) | `GetCountDeep`, `GetReservedDeep`, `AsAtDeep`, `Deepen`, `ForEachDeep`, `ForEachDeepRev`, `ForEachDeepNoskip`, `ForEachDeepNoskipRev`. | All except Text and bytes. `Deepen` requires type erasure or a deep element type. `AsAtDeep` needs usable positional access; composition alone does not provide it. |

## Mutation, comparison, and descriptors

| Component | Public methods | Used by |
| --- | --- | --- |
| [`Assignment`](./Assignment.hpp) | `Assign`, `SwapContents`. | All except maps and the non-assigning handles listed below. Maps' own `Assign` overloads are not supplied by this component. |
| [`Emplacement`](./Emplacement.hpp) | `Emplace`, `EmplaceAt`, `New`. `EmplaceAt` needs linear indexing; `New` requires a single non-heap dimension. | `Any` / `TAny`, Lists, Verbs, Pairs, inline holders, `TSlots`, and handles with the component. `THive` has its own `Emplace`; maps, sets, and tables do not compose `Emplacement`. |
| [`Insertion`](./Insertion.hpp) | `Insert`, `InsertNulled`, `InsertDefault`, `InsertAt`, `InsertNulledAt`, `InsertDefaultAt`, `Resize`, `Fill`, `FillDefault`, `Replace`, `Compose`, `ComposeAt`, `Concat`, `ConcatAt`, `GatherFrom`, `GatherFromReverse`. | Lists, Verbs, Text and bytes, `TSlots`. Positional insertion, composition, and concatenation require linear indexing; resize/fill also require a single dimension. `Replace` supports text arguments on null-terminated text and compatible typed linear sequences; matches do not overlap. `TSlots` is coverage-indexed. |
| [`InsertionOperators`](./InsertionOperators.hpp) | `operator<<`, `operator>>`; `>>` inserts at the front for linear indexing and otherwise uses ordinary insertion. | Lists, Text and bytes, `TSlots`, and `Neat` (which provides its own `Insert`). |
| [`InsertionOperatorsConcat`](./InsertionOperatorsConcat.hpp) | `operator+=`, `operator-=` (trim); the header also supplies non-member `operator+` for enabled containers and compatible operands. | Lists, Text and bytes. |
| [`Merging`](./Merging.hpp) | `Merge`, `MergeAt`, `MergeRange`, `MergeRangeAt`. Positional forms require linear indexing. The key/value `Merge` needs a multidimensional hash index, and the conflict-handler `MergeRange` needs multiple dimensions. | Lists, Verbs, `Text` / `Path`, maps, sets, tables, `TSlots`. |
| [`MergingOperators`](./MergingOperators.hpp) | `operator<<=`, `operator>>=`; `>>=` uses front insertion only for linear indexing and otherwise delegates to `Merge`. | Lists, `Text` / `Path`, sets, tables, `TSlots`, `Neat` (which provides its own `Merge`). Maps and Verbs have `Merging` but do not compose `MergingOperators`. |
| [`Removal`](./Removal.hpp) | `Erase`, `EraseAt`, `Trim`, `Optimize`, `Clear`, `Reset`. `Erase` and `Optimize` need capacity for multiple elements; `EraseAt` and `Trim` additionally require linear indexing. | `Any` / `TAny`, Lists, Verbs, Text and bytes, maps, sets, tables, Pairs, `Ref` and sparse `Pin`, `THive`, `TSlots`. `Neat` gets `Clear` and `Reset` through its composite interface instead. |
| [`Conversion`](./Conversion.hpp) | `ConvertTo`, with overloads for single-element and multi-element destinations. | `Any` / `TAny`, Lists, Verbs, Text and bytes, maps, sets, tables, Pairs, `THive`, and `TSlots`. |
| [`Comparison`](./Comparison.hpp) | `Compare`, `CompareEqual`, `CompareOne`, `CompareOneEqual`, `CompareOneEx`, `CompareOneEqualEx`, `CompareHashes`, `Matches`, `MatchesExt`, `Find`, `FindReverse`, `FindEx`, `FindExReverse`, `FindRange`, `Contains`, `ContainsRange`, `ContainsEx`, `operator==`, `operator<=>`. | All except `Neat`. `Find` needs a multi-element receiver, reverse item search also needs contiguous storage, and `FindRange` needs linear indexing for both operands. `CompareHashes` needs hash comparison enabled and `GetHash` on both operands. |
| [`Descriptor`](./Descriptor.hpp) | `Set`, `ExtractTag`, `ExtractData`, `ExtractDataAs`, `FindType`, `GetMember`. | `Many`, `Recipe`, `Tag` / `TTag`, Verbs, and `Neat`. Not `TMany`. |
| [`Interpolation`](./Interpolation.hpp) | No public methods. | Not selected by a built-in container. |
| [`Extrapolation`](./Extrapolation.hpp) | No public methods. | Not selected by a built-in container. |

## State components

[`StateStack`](./State-Stack.hpp) collects runtime state requests unless the
composition supplies an explicit state stack. It provides `IsDisowned`,
`IsValid`, and `IsDefaultState`, including for an empty `StateStack<>`.
`GetState`, `SetState`, `GetUnconstrainedState`, and `ResetState` need at
least one stored state. `IsMissing` and `ResetMissing` need support for
`Past` or `Future`. Inline holders and handles use an explicit empty stack;
`Neat` uses one too, but checks nested missing state via `IndexedComposite`.

| State component | Public methods | Used by |
| --- | --- | --- |
| [`Compressed`](../States/Compressed.hpp) | `IsCompressed`, `EnableCompressed`, `DisableCompressed`. | Lists, Verbs, Text and bytes, maps, sets, tables, `THive`, `TSlots`. |
| [`Disowned`](../States/Disowned.hpp) | No public methods of its own. Query through `StateStack::IsDisowned`. | `Any` / `TAny`, Lists, Verbs, Text and bytes, maps, sets, tables, heap-backed Pairs. |
| [`Encrypted`](../States/Encrypted.hpp) | `IsEncrypted`, `EnableEncrypted`, `DisableEncrypted`. | Lists, Verbs, Text and bytes, maps, sets, tables, heap-backed Pairs, `THive`, `TSlots`. |
| [`Future`](../States/Future.hpp) | `IsFuture`, `EnableFuture`, `DisableFuture`. | `Any` / `TAny`, Lists, Verbs. |
| [`Or`](../States/Or.hpp) | `IsOr`, `EnableOr`, `DisableOr`. | Lists and Verbs. |
| [`Past`](../States/Past.hpp) | `IsPast`, `EnablePast`, `DisablePast`. | `Any` / `TAny`, Lists, Verbs. |
| [`Pinned`](../States/Pinned.hpp) | `IsPinned`, `Pin`, `Unpin`. | Not selected by a built-in composition; `TPin` implements these methods with its own flag. |
| [`Sorted`](../States/Sorted.hpp) | `IsSorted`, `EnableSorting`, `DisableSorting`. | Maps and sets. The default types expose sorting toggles; the `Sorted` and `Unsorted` aliases fix the state and only expose the query. |
| [`Tagged`](../States/Tagged.hpp) | `IsTagConstrained`, `EnableTagConstrained`, `DisableTagConstrained`. | Inherited through `TaggedStack` by `Tag` / `TTag`; the tag type determines whether the state is static or variable. |
| [`Tracked`](../States/Tracked.hpp) | `IsTracked`, `EnableTracking`, `DisableTracking`. | Not selected by a built-in container. |
| [`Typed`](../States/Typed.hpp) | `IsTypeConstrained`, `EnableTypeConstrained`, `DisableTypeConstrained`. | Inherited through `TypedStack`. The state can be static per dimension, and the handles with an empty state stack expose no runtime toggle. |
| [`Verbed`](../States/Verbed.hpp) | `IsVerbConstrained`, `EnableVerbConstrained`, `DisableVerbConstrained`. | Inherited through `VerbedStack` by Verbs. |

The state toggles require a variable state and a receiver with state storage.
`IsCompressed`, `IsEncrypted`, and `IsSorted` query flags; the state
component by itself does not transform or reorder the data.

## Handle composition

All handles use `CountStatic`, `StateStack<>`, `HashEmergent`, `Deepening`,
and `Comparison`. Embedded handles have `IterationOperators`; local typed
handles do not. Typed handles and their pairs require a build without forced
type erasure.

| Single handle ([declarations](../../Handle.hpp)) | Storage and ownership | `Assignment` / `Emplacement` |
| --- | --- | --- |
| `Handle`, `HandleMut` | `HeapReference`, `TypedStack`, `OwnershipDeepReference`. | `HandleMut` only. |
| `HandleDisowned`, `HandleDisownedMut` | `HeapReference`, `TypedStack`, no ownership component. | `HandleDisownedMut` only. |
| Embedded `THandle<T&>` | `HeapReference`, `TypedStatic`; dense uses `ReserveEmergent` and `OwnershipStack`, sparse uses `OwnershipDeepReference`. | Both components on dense and sparse specializations; mutability still applies. |
| `THandleEmergent<T&>` | `HeapReference`, `TypedStatic`; dense uses `ReserveEmergent` and `OwnershipEmergent`, sparse uses `OwnershipDeepEmergent`. | Both components on dense and sparse specializations; mutability still applies. |
| `THandleDisowned<T&>` | `HeapReference`, `TypedStatic`, no ownership component. | Both components; mutability still applies. |
| Local `THandle<T>` | `TypedStatic`; dense uses `Stack`, sparse uses `HeapMovable`, `ReserveEmergent`, `OwnershipStack`, and `OwnershipDeepHeap`. | Both components. |

`THandlePair` always adds `Multitype`, `Multiprovider`, `Multidimensional`,
and `ReserveStatic`. Its [`HandlePair.hpp`](../../HandlePair.hpp)
specializations add the following:

| Pair arguments | Storage and enabled ownership by dimension | `Assignment` / `Emplacement` |
| --- | --- | --- |
| Two type-erased handles (`Handle`/`Handle`, `HandleMut`/`HandleMut`, or `Handle`/`HandleMut`) | `TypedStack`, `HeapReference`, `MultiownDeep` over `OwnershipDeepReference`. | Both components if the value handle is mutable. |
| Two embedded `THandle` references | `TypedStatic`, `HeapReference`; dense dimensions use `Multiown` over `OwnershipStack`, sparse dimensions use `MultiownDeep` over `OwnershipDeepReference`. | Both components. |
| Two `THandleEmergent` references | `TypedStatic`, `HeapReference`; dense dimensions use `Multiown` over `OwnershipEmergent`, sparse dimensions use `MultiownDeep` over `OwnershipDeepEmergent`. | Neither component. |
| Two local `THandle` values | `TypedStatic`; dense dimensions use `Stack`, sparse dimensions use `HeapMovable` with `Multiown` over `OwnershipStack` and `MultiownDeep` over `OwnershipDeepHeap`. | Both components. |

## Common composition methods

[`Component::Container`](../Container.hpp) is the wrapper, not a component.
It supplies `CountHeapProviders`, `GetDimensions`, `GetHandle`, `GetSlice`,
`Apply`, `Get`, `As`, `AssignAbsorb`, `IsMissingDeep`, and `ReinterpretAs`,
subject to the receiver and operation. For example, typed `As<T>()` requires
contiguous storage; maps instead use indexed access or key lookup. Concrete
containers and handles may replace these methods or expose additional
ones. Out-of-line component template definitions are in
[`Annies/Functional`](../Functional/).