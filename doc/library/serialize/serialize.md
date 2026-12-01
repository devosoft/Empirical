# Serialize


## Checked byte buffers and explicit portable encodings

`emp::ToBytes(value)` creates a binary string using existing serialization hooks.
`emp::FromBytes<T>(bytes)` reconstructs a default-constructible value; the overload
`FromBytes(bytes, existing_value, byte_limit)` loads into an existing instance.
Results use `expected` with a `SerialError` containing a message and byte offset.
Trailing bytes, truncation, and configured container limits are checked. A failed
load into an existing instance may partially update it unless the type itself
provides transactional loading. `LoadWithLimit` temporarily tightens a container
byte limit for one load operation.

`Bits::SerializePortable(pod)` opts into logical-bit version 1: a version byte,
logical count, and low-bit-first octets independent of machine word layout.
Fixed-size/capped containers reject incompatible counts before resizing.
Nonzero padding bits and unknown versions are rejected. The existing `Serialize`
representation is unchanged. `SerialPod::SerializeBits` exposes the same primitive.

`SurfaceBody::SerializePortable` and `PhysicsBody::SerializePortable` opt into
versioned activity-aware state without machine-width inactive sentinels.
Inactive state is normalized on load; inactive geometry and physics payloads are
discarded. Active decoded fields are checked before conversion. A loaded active
body still needs its owning surface to establish normal ownership/version links.
Existing body serialization remains unchanged.

`make -C tests/serialize test-portable-interop CXX=clang++` compares optimized native
and WebAssembly output for every discrete angle and representative portable state.
This optional target requires Emscripten and Node.js.
