import json
o = json.loads('{"server": {"host": "example.org", "port": 443, "tls": {"enabled": true, "version": "1.3"}}, "debug": false, "limits": {"cpu": 4, "mem": {"soft": 512, "hard": 1024}}, "name": "edge"}')
n = 0
def fmt(v):
    if isinstance(v, bool): return 'true' if v else 'false'
    return str(v)
def walk(obj, prefix):
    global n
    for k, v in obj.items():
        p = prefix + "." + k if prefix else k
        if isinstance(v, dict):
            walk(v, p)
        else:
            print("%s = %s" % (p, fmt(v))); n += 1
walk(o, "")
print("leaves=%d" % n)
