package main

import (
	"math/rand"
	"testing"
	"time"
)

func TestDelivery(t *testing.T) {
	now := time.Unix(100, 0)
	rng := rand.New(rand.NewSource(1))
	previous := time.Time{}
	for i := 0; i < 1000; i++ {
		at := delivery(now, previous, 50*time.Millisecond, 20*time.Millisecond, rng)
		if at.Before(previous) || at.Before(now.Add(30*time.Millisecond)) || at.After(now.Add(70*time.Millisecond)) {
			t.Fatal("jitter reordered bytes or exceeded limits")
		}
		previous = at
	}
	if delivery(now, time.Time{}, 0, 0, rng) != now {
		t.Fatal("zero-delay fixture changed timing")
	}
}
