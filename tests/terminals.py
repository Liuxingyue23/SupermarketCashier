"""Isolated end-to-end checkout using two independently authenticated sessions."""
import concurrent.futures
import http.client
import json
import shutil
import sqlite3
import subprocess
import sys
import tempfile
import threading
import uuid
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "server"))
from serve import Gateway


def post(port, path, body, token=""):
    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=30)
    try:
        connection.request("POST", "/" + path, json.dumps(body),
                           {"Content-Type": "application/json", "Authorization": "Bearer " + token})
        response = connection.getresponse()
        return response.status, json.loads(response.read())
    finally:
        connection.close()


def exercise(exe):
    # Insert one unit via the real console, including a second invalid product.
    data = "terminal-test\nterminal-test\nadmin\nterminal-test\n2\nX\n1234\nTea\n0.29\n1\n0\n2\nY\n4567\nBad\n-5\n-3\n-2\n7\n"
    result = subprocess.run([str(exe)], input=data.encode(), capture_output=True, check=True, timeout=25)
    assert b"terminal-test" not in result.stdout + result.stderr
    add = b"admin\nterminal-test\n5\nshop\nclerk testing\n2\n7\n"
    created = subprocess.run([str(exe)], input=add, capture_output=True, check=True, timeout=25)
    assert b"clerk testing" not in created.stdout + created.stderr
    server = Gateway(("127.0.0.1", 0), exe)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    port = server.server_port
    try:
        assert post(port, "products", {})[0] == 401
        assert post(port, "login", {"username": "shop", "password": "clerk testing"})[0] == 200
        tokens = [post(port, "login", {"username": "admin", "password": "terminal-test"})[1]["token"]
                  for _ in range(2)]
        assert tokens[0] != tokens[1]
        catalog = post(port, "products", {}, tokens[0])[1]["products"]
        assert len(catalog) == 1 and catalog[0]["cents"] == 29
        line = {"id": "X", "name": "Tea", "cents": 29, "qty": 1}
        orders = [{"items": [line], "paid": 100, "key": str(uuid.uuid4())} for _ in tokens]
        with concurrent.futures.ThreadPoolExecutor(2) as pool:
            results = list(pool.map(lambda i: post(port,"checkout",orders[i],tokens[i]), range(2)))
        assert sorted(r[0] for r in results) == [200,409], results
        i = next(i for i,r in enumerate(results) if r[0]==200)
        assert results[i][1]["change"] == 71
        assert post(port,"checkout",orders[i],tokens[i]) == results[i]
        assert post(port,"checkout",dict(orders[i],paid=200),tokens[i])[0] == 409
        assert post(port,"logout",{},tokens[i])[0] == 200
        assert post(port,"products",{},tokens[i])[0] == 401
        db = sqlite3.connect(exe.parent / "goods.db")
        try:
            assert db.execute("SELECT count(*) FROM sales").fetchone() == (1,)
            assert db.execute("SELECT quantity FROM products").fetchall() == [(0,)]
            assert db.execute("SELECT COUNT(*) FROM terminal_requests").fetchone() == (1,)
            # Even a disable/re-enable cycle must invalidate outstanding sessions.
            db.execute("UPDATE users SET status=0 WHERE username='admin'")
            db.execute("UPDATE users SET status=1 WHERE username='admin'")
            db.commit()
            assert post(port,"products",{},tokens[1-i])[0] == 401
        finally:
            db.close()
    finally:
        server.shutdown()
        thread.join()
        server.server_close()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        program = Path(shutil.copy2(sys.argv[1], tmp))
        exercise(program)
    print("PASS: console input, terminal contention, retry, logout")
