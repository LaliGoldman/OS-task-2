#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define NTEAMS   3
#define RUNNERS  5
#define TARGET   30

int
main(int argc, char *argv[])
{
  int favoritism = 50;
  int lock_id;
  int i, pid;

  if(argc > 1)
    favoritism = atoi(argv[1]);

  if(race_init(TARGET) < 0){
    printf("relay_race: race_init failed\n");
    exit(1);
  }

  lock_id = israeli_create(favoritism);
  if(lock_id < 0){
    printf("relay_race: israeli_create failed\n");
    exit(1);
  }

  for(i = 0; i < NTEAMS * RUNNERS; i++){
    pid = fork();
    if(pid == 0){
      int team = i / RUNNERS;
      int score;

      setgid(team);
      for(;;){
        if(race_finished() >= 0)
          exit(0);

        if(israeli_acquire(lock_id) < 0)
          exit(1);

        if(race_finished() >= 0){
          israeli_release(lock_id);
          exit(0);
        }

        score = race_inc_score(team);
        if(score < 0){
          israeli_release(lock_id);
          exit(1);
        }

        printf("Runner %d (Team %d) acquired the baton\n", getpid(), team);
        printf("Team %d score = %d\n", team, score);

        israeli_release(lock_id);

        if(score >= TARGET || race_finished() >= 0)
          exit(0);

        sleep(1);
      }
    }
    if(pid < 0){
      printf("relay_race: fork failed\n");
      exit(1);
    }
  }

  for(i = 0; i < NTEAMS * RUNNERS; i++)
    wait(0);

  i = race_finished();
  if(i >= 0)
    printf("relay_race: Team %d wins (favoritism=%d)\n", i, favoritism);
  else
    printf("relay_race: no winner recorded\n");

  israeli_destroy(lock_id);
  exit(0);
}
