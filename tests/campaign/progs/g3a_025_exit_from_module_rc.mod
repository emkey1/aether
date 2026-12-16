mod Codes {
    export fn classify(v: Int) -> Text {
        if v < 0 {
            ret "negative";
        }
        if v == 0 {
            ret "zero";
        }
        ret "ok";
    }

    fn codeOf(v: Int) -> Int {
        if v < 0 {
            ret 3;
        }
        if v == 0 {
            ret 2;
        }
        ret 0;
    }

    export fn worst(vals: Int[]) -> Int {
        let w: Int = 0;
        loop v in vals {
            w = max(w, codeOf(v));
        }
        ret w;
    }

    export fn bail(code: Int) -> Void {
        fx {
            println("bail ", code);
            exit(code);
        }
        ret;
    }
}
