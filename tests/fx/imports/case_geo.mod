// A module whose type and function differ only by case.
mod CaseGeo {
    export type Span {
        lo: Int;
        hi: Int;
    }

    export fn span(a: Int, b: Int) -> Span {
        ret new Span { lo: a, hi: b };
    }
}
