mod toon_tools_wrong {
    fn show(n: ToonNode) -> Int { ret toon_get_int(n, "a"); }
    export fn first(t: Text) -> Int { ret show(toon_parse(t)); }
    export fn second(t: Text) -> Int {
        let d: ToonDoc = toon_parse(t);
        ret toon_get_int(d, "a");
    }
}
