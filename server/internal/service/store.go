package service

import (
	"context"
	"sort"
	"sync"
	"time"

	"github.com/jackc/pgx/v5/pgxpool"
)

type Score struct {
	PlayerID string `json:"player_id"`
	Score    int32  `json:"score"`
}

type Store interface {
	Submit(context.Context, string, int32) error
	Top(context.Context, bool, int) ([]Score, error)
	Close()
}

type MemoryStore struct {
	mu      sync.RWMutex
	career  map[string]int32
	monthly map[string]map[string]int32
}

func NewMemoryStore() *MemoryStore {
	return &MemoryStore{career: map[string]int32{}, monthly: map[string]map[string]int32{}}
}

func (s *MemoryStore) Submit(_ context.Context, playerID string, score int32) error {
	s.mu.Lock()
	defer s.mu.Unlock()
	if score > s.career[playerID] {
		s.career[playerID] = score
	}
	month := time.Now().UTC().Format("200601")
	if s.monthly[month] == nil {
		s.monthly[month] = map[string]int32{}
	}
	if score > s.monthly[month][playerID] {
		s.monthly[month][playerID] = score
	}
	return nil
}

func (s *MemoryStore) Top(_ context.Context, monthly bool, limit int) ([]Score, error) {
	s.mu.RLock()
	defer s.mu.RUnlock()
	source := s.career
	if monthly {
		source = s.monthly[time.Now().UTC().Format("200601")]
	}
	result := make([]Score, 0, len(source))
	for id, score := range source {
		result = append(result, Score{id, score})
	}
	sortScores(result)
	if len(result) > limit {
		result = result[:limit]
	}
	return result, nil
}

func (s *MemoryStore) Close() {}

type PostgresStore struct {
	pool *pgxpool.Pool
}

func NewPostgresStore(ctx context.Context, databaseURL string) (*PostgresStore, error) {
	pool, err := pgxpool.New(ctx, databaseURL)
	if err != nil {
		return nil, err
	}
	if err = pool.Ping(ctx); err != nil {
		pool.Close()
		return nil, err
	}
	store := &PostgresStore{pool: pool}
	if err = store.migrate(ctx); err != nil {
		pool.Close()
		return nil, err
	}
	return store, nil
}

func (s *PostgresStore) migrate(ctx context.Context) error {
	_, err := s.pool.Exec(ctx, `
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
`)
	return err
}

func (s *PostgresStore) Submit(ctx context.Context, playerID string, score int32) error {
	month := time.Now().UTC().Format("200601")
	tx, err := s.pool.Begin(ctx)
	if err != nil {
		return err
	}
	defer tx.Rollback(ctx)
	if _, err = tx.Exec(ctx, `
INSERT INTO rankings (player_id, highest_score) VALUES ($1, $2)
ON CONFLICT (player_id) DO UPDATE SET
  highest_score = GREATEST(rankings.highest_score, EXCLUDED.highest_score),
  updated_at = CASE WHEN EXCLUDED.highest_score > rankings.highest_score THEN now() ELSE rankings.updated_at END`,
		playerID, score); err != nil {
		return err
	}
	if _, err = tx.Exec(ctx, `
INSERT INTO monthly_rankings (month_key, player_id, highest_score) VALUES ($1, $2, $3)
ON CONFLICT (month_key, player_id) DO UPDATE SET
  highest_score = GREATEST(monthly_rankings.highest_score, EXCLUDED.highest_score),
  updated_at = CASE WHEN EXCLUDED.highest_score > monthly_rankings.highest_score THEN now() ELSE monthly_rankings.updated_at END`,
		month, playerID, score); err != nil {
		return err
	}
	return tx.Commit(ctx)
}

func (s *PostgresStore) Top(ctx context.Context, monthly bool, limit int) ([]Score, error) {
	query := `SELECT player_id, highest_score FROM rankings
		ORDER BY highest_score DESC, updated_at, player_id LIMIT $1`
	args := []any{limit}
	if monthly {
		query = `SELECT player_id, highest_score FROM monthly_rankings WHERE month_key = $1
			ORDER BY highest_score DESC, updated_at, player_id LIMIT $2`
		args = []any{time.Now().UTC().Format("200601"), limit}
	}
	rows, err := s.pool.Query(ctx, query, args...)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var result []Score
	for rows.Next() {
		var item Score
		if err := rows.Scan(&item.PlayerID, &item.Score); err != nil {
			return nil, err
		}
		result = append(result, item)
	}
	return result, rows.Err()
}

func (s *PostgresStore) Close() { s.pool.Close() }

func sortScores(scores []Score) {
	sort.Slice(scores, func(i, j int) bool {
		if scores[i].Score == scores[j].Score {
			return scores[i].PlayerID < scores[j].PlayerID
		}
		return scores[i].Score > scores[j].Score
	})
}
