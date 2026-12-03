mod toon_tools {
    export type Holder { doc: ToonDoc; }
    export fn load(t: Text) -> ToonDoc { ret toon_parse(t); }
    export fn top(d: ToonDoc) -> ToonNode { ret toon_root(d); }
    export fn hold(t: Text) -> Holder { ret new Holder { doc: toon_parse(t) }; }
}
