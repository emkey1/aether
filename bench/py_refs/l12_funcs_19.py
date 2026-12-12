for name in ["ada lovelace", "alan turing", "grace brewster hopper", "edsger dijkstra"]:
    ws = name.split(" ")
    ws = [w[0].upper() + w[1:] for w in ws]
    print(" ".join(ws) + " [" + "".join(w[0] for w in ws) + "]")
