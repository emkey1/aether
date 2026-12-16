mod ScoreUtils {
    export const BaseScore: Int = 50;

    export type Span {
        lo: Int;
        hi: Int;
        fn width() -> Int { ret self.hi - self.lo; }
    }

    @pure
    export fn clampScore(score: Int) -> Int {
        if score < 0 { ret 0; }
        if score > 100 { ret 100; }
        ret score;
    }

    export fn makeSpan(a: Int, b: Int) -> Span {
        if a <= b { ret new Span { lo: a, hi: b }; }
        ret new Span { lo: b, hi: a };
    }

    export fn upper(s: Text) -> Text {
        ret "<" + s + ">";
    }

    export fn labels(n: Int) -> Text[] {
        let out: Text[] = [];
        loop i in 0..n { out = out + ["L" + int_to_text(i)]; }
        ret out;
    }
}
