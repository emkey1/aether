mod checked_parse {
    export type Reading { text: Text; fn value() -> Real { let (x, ok) = try_parse_real(self.text); ret x; } }
    export fn whole(t: Text) -> Int { let (n, ok) = try_parse_int(t); if ok { ret n; } ret -1; }
    @pure
    export fn both(t: Text) -> Int { let p = try_parse_int(t); ret p.0; }
    export fn there(name: Text) -> Bool { fx { let (s, ok) = try_read_file(name); ret ok; } ret true; }
}
