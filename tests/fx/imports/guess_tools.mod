mod GuessTools {
    export const MaxScore: Int = 100;

    export fn clampScore(score: Int) -> Int {
        if score > MaxScore {
            ret MaxScore;
        }
        ret score;
    }

    // Private: a guess at `label` must not be pointed here.
    fn labelPass(score: Int) -> Bool {
        ret score >= 50;
    }

    export fn labelScore(score: Int) -> Text {
        if labelPass(score) {
            ret "pass";
        }
        ret "fail";
    }
}
