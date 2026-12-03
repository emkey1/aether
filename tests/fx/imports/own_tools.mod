mod own_tools {
    export const UNIT: Text = "cm";
    fn help(x: Int) -> Text { ret "module " + int_to_text(x); }
    export fn show(x: Int) -> Text { ret help(x); }
    export fn twice(x: Int) -> Text { ret show(x) + " " + show(x + 1); }
    export fn full(x: Int) -> Text { ret own_tools.help(x); }
    export fn down(x: Int) -> Text { if x <= 0 { ret "end"; } ret down(x - 1); }
}
