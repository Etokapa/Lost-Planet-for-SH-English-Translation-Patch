CREATE TABLE IF NOT EXISTS rankings (
    player_id char(12) PRIMARY KEY,
    highest_score integer NOT NULL CHECK (highest_score >= 0),
    updated_at timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE IF NOT EXISTS monthly_rankings (
    month_key char(6) NOT NULL,
    player_id char(12) NOT NULL,
    highest_score integer NOT NULL CHECK (highest_score >= 0),
    updated_at timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (month_key, player_id)
);
