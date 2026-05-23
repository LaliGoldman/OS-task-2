#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "spinlock.h"

#define NTEAMS 8

static int team_scores[NTEAMS];
static int race_target = 30;
static int race_over;
static int winning_team;
static struct spinlock race_lock;

void
race_reset(void)
{
  acquire(&race_lock);
  for(int i = 0; i < NTEAMS; i++)
    team_scores[i] = 0;
  race_over = 0;
  winning_team = -1;
  release(&race_lock);
}

void
raceinit(void)
{
  initlock(&race_lock, "race");
  race_reset();
}

uint64
sys_race_init(void)
{
  int target;

  argint(0, &target);
  if(target <= 0)
    return -1;

  acquire(&race_lock);
  race_target = target;
  for(int i = 0; i < NTEAMS; i++)
    team_scores[i] = 0;
  race_over = 0;
  winning_team = -1;
  release(&race_lock);
  return 0;
}

uint64
sys_race_inc_score(void)
{
  int team;
  int score;

  argint(0, &team);
  if(team < 0 || team >= NTEAMS)
    return -1;

  acquire(&race_lock);
  if(race_over){
    release(&race_lock);
    return -1;
  }
  team_scores[team]++;
  score = team_scores[team];
  if(score >= race_target){
    race_over = 1;
    winning_team = team;
  }
  release(&race_lock);
  return score;
}

uint64
sys_race_get_score(void)
{
  int team;
  int score;

  argint(0, &team);
  if(team < 0 || team >= NTEAMS)
    return -1;

  acquire(&race_lock);
  score = team_scores[team];
  release(&race_lock);
  return score;
}

uint64
sys_race_finished(void)
{
  int done;

  acquire(&race_lock);
  done = race_over ? winning_team : -1;
  release(&race_lock);
  return done;
}
