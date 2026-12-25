## Extended copy-on-write snapshots (2.6.0 alpha2)

Long strings (at least 256 bytes) keep an immutable, reference-counted UTF-8 payload across snapshot and result copies. The source retains its ordinary buffer; transferred wrappers can read their shared immutable bytes. Internal in-place append and the legacy SDK mutable-reference accessor detach. Short strings remain cheap inline copies.

Flat scalar-only lists, dictionaries and sets with at least 32 entries can cache an immutable snapshot payload and share it across worker and result wrappers. The payload contains no Value pointers or GC edges. Length, list indexing and dictionary lookup/membership read the frozen representation directly. Ordered dictionary/set behavior and numeric-equivalent keys are preserved. A mutable collection access materializes private local wrappers; operations requiring a legacy collection view may materialize on read too. Typed lists/sets keep their element constraints. Source snapshots are revalidated before reuse to catch retained raw-reference changes.

Nested mutable collections, shared/aliased scalar wrappers, unsupported values, small collections, and builds with native collection optimizations disabled retain the existing graph-copy path. Large strings and eligible flat collections nested within a graph can still benefit; aliases between mutable objects within that graph remain preserved by the normal memoized copier. This is not arbitrary shared mutable memory and it does not change the restrictions on cyclic/unsupported transferred data.

The private native SDK ABI is bumped to 9 because the Value virtual interface and internal layouts changed. Native DLLs/extensions must be rebuilt with the new SDK. Native SDK loading remains incompatible with multitasks.
