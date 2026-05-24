#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

#define MAX_TEAMS 5

static int team_scores[MAX_TEAMS];
static struct spinlock team_scores_lock;
static int race_started;
static int runners_ready;
static struct spinlock race_start_lock;

void
team_scores_init(void)
{
  initlock(&team_scores_lock, "team_scores");
  initlock(&race_start_lock, "race_start");
  for (int i = 0; i < MAX_TEAMS; i++) {
    team_scores[i] = 0;
  }
  race_started = 0;
  runners_ready = 0;
}

int
increment_team_score(int team_id)
{
  if (team_id < 0 || team_id >= MAX_TEAMS)
    return -1;

  acquire(&team_scores_lock);
  team_scores[team_id]++;
  int new_score = team_scores[team_id];
  release(&team_scores_lock);

  return new_score;
}

int
get_team_score(int team_id)
{
  if (team_id < 0 || team_id >= MAX_TEAMS)
    return -1;

  acquire(&team_scores_lock);
  int score = team_scores[team_id];
  release(&team_scores_lock);

  return score;
}

void
reset_team_scores(void)
{
  acquire(&team_scores_lock);
  for (int i = 0; i < MAX_TEAMS; i++) {
    team_scores[i] = 0;
  }
  release(&team_scores_lock);

  acquire(&race_start_lock);
  race_started = 0;
  runners_ready = 0;
  release(&race_start_lock);
}

void
wait_for_all_runners(int total_runners)
{
  acquire(&race_start_lock);
  while (runners_ready < total_runners) {
    sleep(&runners_ready, &race_start_lock);
  }
  release(&race_start_lock);
}

void
start_race(void)
{
  acquire(&race_start_lock);
  race_started = 1;
  release(&race_start_lock);
  wakeup(&race_started);
}

void
wait_for_race_start(void)
{
  acquire(&race_start_lock);
  runners_ready++;
  wakeup(&runners_ready);  

  while (race_started == 0) {
    sleep(&race_started, &race_start_lock);
  }
  release(&race_start_lock);
}
