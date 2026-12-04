mod type_and_prefix {
    export type Shelf { n: Int; }
    export fn shelf_new(n: Int) -> Shelf { ret new Shelf { n: n }; }
    export fn shelf_size(s: Shelf) -> Int { ret s.n; }
}
