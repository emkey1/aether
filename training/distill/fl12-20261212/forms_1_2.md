
## Forms added in Aether 1.1 and 1.2

Write the 1.2 way. Where a task does one of these things, use the form named, not the older way around it:

- grouping, counting or looking up by an integer id or code: a `Map[Int, V]` keyed by the id itself, not parallel
  arrays and not Text keys;
- adding to a list: `xs += [v];`, not `xs = xs + [v];`;
- printing JSON: build the record, list or map and print `toon_encode(v)`; put a Text into JSON text with
  `json_escape(t)`; never assemble JSON by concatenating pieces, and never print JSON written out as a literal;
- looking at the bytes of a text: an `MStream` from `mstream_from_text`, read with `mstream_bytes` or
  `mstream_byte_at`;
- ranking records: `sorted_by` / `sorted_by_desc`, not a hand-written sort;
- changing a list in a helper: a function that writes into its array parameter and returns nothing
  (`fn rotate(xs: Int[]) -> Void`), called on the caller's list, not the same code repeated in `main` and not a
  function that returns a new list;
- replacing a run of elements or characters at known positions: a slice write (`xs[2..5] = [0, 0, 0];`,
  `label[0..3] = "NEW";`), not a loop over the elements and not prefix + new + suffix.

Compute every output line from the data; never print a result worked out in advance. The forms:

- **Int map keys.** A map may be keyed by `Int`: `let owner: Map[Int, Text] = {101: "Ada", 102: "Lin"};`, then
  `owner[103] = "Kim";`, `has(owner, 101)`, `get(owner, 104, "none")`, `remove(owner, 102);` and `loop k in owner { }`
  all take the Int itself. `keys(owner)` is an `Int[]` in insertion order; `sorted(keys(owner))` is ascending. Never
  turn an Int key into Text.
- **A function can change the caller's array.** A function that writes into an array parameter and does not return
  it changes the caller's array: `fn clampAll(xs: Int[], hi: Int) -> Void { loop i in 0..length(xs) { if xs[i] > hi {
  xs[i] = hi; } } }`, then `clampAll(data, 10);` changes `data`. One that returns the array (`xs = f(xs);`) works on a
  copy.
- **Slice writes.** `track[1..3] = [21, 22, 23];` replaces elements 1 and 2 (the end is excluded; the new run may be
  longer or shorter). A Text slice writes too: `code[0..1] = "J";`.
- **Appending.** `xs += [4];` appends, also to an element or a field: `groups[g] += [item];`.
- **Sorted-array builtins.** On an ascending array, `binary_search(xs, v)` is the first index of `v` or `-1`, and
  `lower_bound(xs, v)` is the first index whose element is not below `v` (`length(xs)` when every element is).
  `unique(xs)` keeps each value's first occurrence, in order.
- **Sorting records.** `sorted_by(rs, "field")` and `sorted_by_desc(rs, "field")` sort by one `Int`, `Real` or `Text`
  field and are stable, also for a type with methods: sort by the tie-breaking field first, then by the main field.
- **JSON text.** `toon_encode(v)` writes a value, list, map or record as compact one-line JSON (`{"name":"pen",
  "qty":3}` with no spaces; a record's fields in declaration order). `json_escape(t)` escapes a Text for a JSON string.
  `toon_keys(node)` lists an object's keys in document order, and `toon_key_or(node, "items", [])` gives an empty
  node for a missing key.
- **Bytes.** `let ms: MStream = mstream_from_text(t);` then `mstream_bytes(ms)` is every byte as an `Int[]` (0 to
  255) and `mstream_byte_at(ms, i)` one byte; `mstream_write_bytes(ms, [72, 105]);` appends bytes; `mstream_free(ms);`
  when done.
- **Checked writes.** `try_write_file(path, text)`, `try_append_file(path, text)` and `try_mstream_save(ms, path)`
  return `false` where the plain call would stop (a missing directory, no permission), so a program can report a
  failed write and go on. They run inside `fx { }`.
