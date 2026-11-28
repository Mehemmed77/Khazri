-- Khazri: records received from wind nodes (Task 1b)

CREATE TABLE IF NOT EXISTS records (
    id           INTEGER PRIMARY KEY AUTOINCREMENT,
    node_id      INTEGER NOT NULL,
    sent_ts_ms   INTEGER NOT NULL,   -- Unix ms, from the node
    recv_ts_ms   INTEGER NOT NULL,   -- Unix ms, server clock on arrival
    speed        REAL    NOT NULL,   -- m/s
    direction    REAL    NOT NULL    -- degrees, 0–360
);

CREATE INDEX IF NOT EXISTS idx_records_node_time
    ON records (node_id, sent_ts_ms);