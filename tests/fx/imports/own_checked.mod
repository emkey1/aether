mod own_checked { fn try_parse_int(t: Text) -> Text { ret "own " + t; } export fn mine(t: Text) -> Text { ret try_parse_int(t); } }
