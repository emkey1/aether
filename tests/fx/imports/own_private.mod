mod own_private { fn upper(x: Text) -> Text { ret x + "?"; } export fn mine(x: Text) -> Text { ret upper(x); } }
