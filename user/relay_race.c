#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define MAX_TEAMS 5

void runner_process(int team_id, int runner_id, int lock_id, int target_score, int num_teams) {
    setgid(team_id);

    
    wait_for_race_start();

    while (1) {
        
        if (israeli_acquire(lock_id) < 0) {
            printf("Runner %d from Team %d failed to acquire lock\n", runner_id, team_id);
            exit(1);
        }

        int race_over = 0;
        for (int i = 0; i < num_teams; i++) {
            int score = get_team_score(i);
            if (score >= target_score) {
                race_over = 1;
                break;
            }
        }

        if (race_over) {
            israeli_release(lock_id);
            exit(0);
        }

        int my_pid = getpid();
        printf("Runner %d (Team %d) acquired the baton\n", my_pid, team_id);

        int new_score = increment_team_score(team_id);
        printf("Team %d score = %d\n", team_id, new_score);

        int won = (new_score >= target_score);

        if (israeli_release(lock_id) < 0) {
            printf("Runner %d from Team %d failed to release lock\n", runner_id, team_id);
            exit(1);
        }

        if (won) {
            exit(0);  
        }
    }
}

int main(int argc, char *argv[]) {
    if (argc != 5) {
        printf("Usage: relay_race <num_teams> <runners_per_team> <target_score> <favoritism>\n");
        printf("Example: relay_race 3 5 30 50\n");
        exit(1);
    }

    int num_teams = atoi(argv[1]);
    int runners_per_team = atoi(argv[2]);
    int target_score = atoi(argv[3]);
    int favoritism = atoi(argv[4]);

    // Validate inputs
    if (num_teams <= 0 || num_teams > MAX_TEAMS) {
        printf("Error: num_teams must be between 1 and %d\n", MAX_TEAMS);
        exit(1);
    }
    if (runners_per_team <= 0) {
        printf("Error: runners_per_team must be positive\n");
        exit(1);
    }
    if (target_score <= 0) {
        printf("Error: target_score must be positive\n");
        exit(1);
    }
    if (favoritism < 0 || favoritism > 100) {
        printf("Error: favoritism must be between 0 and 100\n");
        exit(1);
    }

    printf("=== Relay Race Tournament ===\n");
    printf("Teams: %d\n", num_teams);
    printf("Runners per team: %d\n", runners_per_team);
    printf("Target score: %d\n", target_score);
    printf("Favoritism: %d%%\n", favoritism);
    printf("=============================\n\n");

    // Reset team scores
    reset_team_scores();

    // Create the baton (Israeli lock)
    int lock_id = israeli_create(favoritism);
    if (lock_id < 0) {
        printf("Failed to create Israeli lock\n");
        exit(1);
    }

    printf("Starting race...\n\n");

    // Create array of team assignments: [0,0,0,0,0, 1,1,1,1,1, 2,2,2,2,2]
    int total_runners = num_teams * runners_per_team;
    int runner_teams[MAX_TEAMS * 16];  
    int idx = 0;
    for (int team = 0; team < num_teams; team++) {
        for (int runner = 0; runner < runners_per_team; runner++) {
            runner_teams[idx++] = team;
        }
    }

    lcg_srand(uptime());
    for (int i = total_runners - 1; i > 0; i--) {
        int j = lcg_rand() % (i + 1);
        int temp = runner_teams[i];
        runner_teams[i] = runner_teams[j];
        runner_teams[j] = temp;
    }

    for (int i = 0; i < total_runners; i++) {
        int team = runner_teams[i];
        int runner_id = i;  

        int pid = fork();
        if (pid < 0) {
            printf("Fork failed\n");
            exit(1);
        }
        if (pid == 0) {
            runner_process(team, runner_id, lock_id, target_score, num_teams);
            exit(0);  
        }
    }

    printf("Waiting for all %d runners to reach the starting line...\n", total_runners);
    wait_for_all_runners(total_runners);

    printf("All runners ready! 🏁 GO! 🏁\n\n");
    start_race();

    // Wait for all runners to finish
    for (int i = 0; i < total_runners; i++) {
        wait(0);
    }

    printf("\n=== Race Complete! ===\n");

    // Determine winner
    int winner = -1;
    int max_score = 0;
    for (int team = 0; team < num_teams; team++) {
        int score = get_team_score(team);
        printf("Team %d: %d points\n", team, score);
        if (score > max_score) {
            max_score = score;
            winner = team;
        }
    }

    printf("\n🏆 Team %d wins with %d points! 🏆\n", winner, max_score);

    // Cleanup
    israeli_destroy(lock_id);

    exit(0);
}
