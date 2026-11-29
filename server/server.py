from flask import Flask, request, jsonify
import time, sqlite3, os

BASE = os.path.dirname(os.path.abspath(__file__))
DB_PATH = os.path.join(BASE, "data", "khazri.db")

os.makedirs(os.path.join(BASE, "data"), exist_ok=True)
with sqlite3.connect(DB_PATH) as db:
    db.executescript(open(os.path.join(BASE, "schema.sql")).read())

app = Flask(__name__)

@app.route("/records", methods=["POST"])
def insert_record():
    recv_ts_ms = int(time.time() * 1000)
    r = request.get_json()

    with sqlite3.connect(DB_PATH) as db:
        for entry in r:
            db.execute(
                "INSERT INTO records (node_id, sent_ts_ms, recv_ts_ms, speed, direction) VALUES (?, ?, ?, ?, ?)",
                (entry["node_id"], entry["ts_ms"], recv_ts_ms, entry["speed"], entry["direction"]),
            )

    return "", 201

@app.route("/records", methods=["GET"])
def get_latest_records():
    with sqlite3.connect(DB_PATH) as db:
        db.row_factory = sqlite3.Row
        rows = db.execute(
            """
                SELECT node_id, sent_ts_ms, recv_ts_ms, speed, direction
                FROM (
                    SELECT *,
                        ROW_NUMBER() OVER (PARTITION BY node_id ORDER BY id DESC) AS rn
                    FROM records
                )
                WHERE rn = 1
                ORDER BY node_id;
            """
        ).fetchall()

    return jsonify([dict(row) for row in rows]), 200


if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5000)