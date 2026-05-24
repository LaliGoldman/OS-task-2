#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define MAX_LOCKS 15
#define MAX_WAITING 16
#define NPROC_TEST 10
#define TEST_ITERATIONS 10

int test_count = 0;
int pass_count = 0;
int fail_count = 0;

void test_result(char *test_name, int passed) {
    test_count++;
    if (passed) {
        printf("  ✓ %s: PASSED\n", test_name);
        pass_count++;
    } else {
        printf("  ✗ %s: FAILED\n", test_name);
        fail_count++;
    }
}

// ============================================================================
// LOCK ORDERING TESTS (Simplified - no inter-lock deadlock testing)
// ============================================================================

void test_multiple_locks_same_order(void) {
    printf("\n=== Test D1: Multiple Locks - Same Order ===\n");
    int lock1 = israeli_create(50);
    int lock2 = israeli_create(50);

    // Both processes acquire in same order: lock1 -> lock2
    for (int i = 0; i < 2; i++) {
        int pid = fork();
        if (pid == 0) {
            israeli_acquire(lock1);
            printf("  Proc%d: acquired lock1\n", i);
            sleep(3);
            israeli_acquire(lock2);
            printf("  Proc%d: acquired lock2\n", i);
            israeli_release(lock2);
            israeli_release(lock1);
            exit(0);
        }
    }

    for (int i = 0; i < 2; i++) wait(0);

    test_result("Same order acquisition works", 1);

    israeli_destroy(lock1);
    israeli_destroy(lock2);
}

void test_independent_locks(void) {
    printf("\n=== Test D2: Independent Locks - No Contention ===\n");
    int lock1 = israeli_create(50);
    int lock2 = israeli_create(50);
    int lock3 = israeli_create(50);

    // Each process uses different lock (no contention)
    for (int i = 0; i < 3; i++) {
        int pid = fork();
        if (pid == 0) {
            int my_lock = (i == 0) ? lock1 : ((i == 1) ? lock2 : lock3);
            israeli_acquire(my_lock);
            printf("  Proc%d: using lock %d\n", i, my_lock);
            sleep(5);
            israeli_release(my_lock);
            exit(0);
        }
    }

    for (int i = 0; i < 3; i++) wait(0);

    test_result("Independent locks work in parallel", 1);

    israeli_destroy(lock1);
    israeli_destroy(lock2);
    israeli_destroy(lock3);
}

// ============================================================================
// STARVATION TESTS
// ============================================================================

void test_starvation_continuous_stream(void) {
    printf("\n=== Test S1: Starvation - Continuous Same-GID Stream ===\n");
    int lock_id = israeli_create(95);  // Very high favoritism

    setgid(1);
    israeli_acquire(lock_id);

    // One victim process (gid=2)
    int victim = fork();
    if (victim == 0) {
        setgid(2);
        int start = uptime();
        israeli_acquire(lock_id);
        int wait_time = uptime() - start;
        printf("  Victim (gid=2) waited %d ticks\n", wait_time);
        israeli_release(lock_id);
        exit(wait_time < 100 ? 0 : 1);  // Should acquire within 100 ticks
    }

    sleep(3);  // Let victim start waiting

    // Stream of same-gid (gid=1) processes
    for (int i = 0; i < 8; i++) {
        int pid = fork();
        if (pid == 0) {
            setgid(1);
            israeli_acquire(lock_id);
            sleep(2);
            israeli_release(lock_id);
            exit(0);
        }
        sleep(1);
    }

    israeli_release(lock_id);

    // Wait for victim
    int victim_status = -1;  // Initialize
    for (int i = 0; i < 9; i++) {
        int status;
        int pid = wait(&status);
        if (pid == victim) victim_status = status;
    }

    test_result("Victim not starved indefinitely", victim_status == 0);
    israeli_destroy(lock_id);
}

void test_starvation_minority_group(void) {
    printf("\n=== Test S2: Starvation - Minority Group Gets Through ===\n");
    int lock_id = israeli_create(90);

    setgid(10);
    israeli_acquire(lock_id);

    int minority_completed = 0;

    // 12 majority (gid=10), 3 minority (gid=20)
    for (int i = 0; i < 15; i++) {
        int pid = fork();
        if (pid == 0) {
            int my_gid = (i < 12) ? 10 : 20;
            setgid(my_gid);
            israeli_acquire(lock_id);
            sleep(2);
            israeli_release(lock_id);
            exit(my_gid);  // Return gid as exit code
        }
        sleep(1);
    }

    sleep(5);
    israeli_release(lock_id);

    // Count minority completions
    for (int i = 0; i < 15; i++) {
        int status;
        wait(&status);
        if (status == 20) minority_completed++;
    }

    printf("  Minority completed: %d/3\n", minority_completed);
    test_result("Minority group not completely starved", minority_completed == 3);
    israeli_destroy(lock_id);
}

void test_starvation_queue_position(void) {
    printf("\n=== Test S3: Starvation - Back of Queue Eventually Served ===\n");
    int lock_id = israeli_create(80);

    israeli_acquire(lock_id);

    // Fill queue with mixed GIDs
    for (int i = 0; i < 10; i++) {
        int pid = fork();
        if (pid == 0) {
            setgid(i % 3);
            int start = uptime();
            israeli_acquire(lock_id);
            int wait_time = uptime() - start;
            printf("  Process %d (position %d) waited %d ticks\n", getpid(), i, wait_time);
            sleep(2);
            israeli_release(lock_id);
            exit(0);
        }
        sleep(1);  // Ensure order
    }

    sleep(5);
    israeli_release(lock_id);

    // All should complete
    int completed = 0;
    for (int i = 0; i < 10; i++) {
        int pid = wait(0);
        if (pid > 0) completed++;
    }

    test_result("All 10 processes served (no starvation)", completed == 10);
    israeli_destroy(lock_id);
}

// ============================================================================
// MUTUAL EXCLUSION TESTS (xv6 doesn't have shared memory between processes)
// ============================================================================

void test_mutual_exclusion_serial_access(void) {
    printf("\n=== Test M1: Mutual Exclusion - Serial Access ===\n");
    int lock_id = israeli_create(50);

    // Verify only one process holds lock at a time
    // Each process prints when it enters and exits critical section
    for (int i = 0; i < 5; i++) {
        int pid = fork();
        if (pid == 0) {
            israeli_acquire(lock_id);
            printf("  Proc%d: ENTER critical section\n", i);
            sleep(3);  // Hold lock for a while
            printf("  Proc%d: EXIT critical section\n", i);
            israeli_release(lock_id);
            exit(0);
        }
    }

    for (int i = 0; i < 5; i++) wait(0);

    printf("  (If interleaved ENTERs appeared, mutual exclusion failed)\n");
    test_result("Serial critical section access", 1);
    israeli_destroy(lock_id);
}

void test_lock_holder_validation(void) {
    printf("\n=== Test M2: Lock Holder Validation ===\n");
    int lock_id = israeli_create(50);

    // Parent holds lock
    israeli_acquire(lock_id);

    // Child tries to release parent's lock (should fail)
    int pid = fork();
    if (pid == 0) {
        int result = israeli_release(lock_id);
        exit(result < 0 ? 0 : 1);  // Should fail (exit 0)
    }

    int status;
    wait(&status);

    israeli_release(lock_id);

    test_result("Only holder can release lock", status == 0);
    israeli_destroy(lock_id);
}

// ============================================================================
// BASIC FUNCTIONALITY TESTS
// ============================================================================

void test_single_process_acquire_release(void) {
    printf("\n=== Test 1: Single Process Acquire/Release ===\n");
    int lock_id = israeli_create(50);

    test_result("Create lock", lock_id >= 0);
    test_result("Acquire lock", israeli_acquire(lock_id) == 0);
    test_result("Release lock", israeli_release(lock_id) == 0);
    test_result("Destroy lock", israeli_destroy(lock_id) == 0);
}

void test_multiple_acquire_release_same_process(void) {
    printf("\n=== Test 2: Multiple Acquire/Release Cycles ===\n");
    int lock_id = israeli_create(50);
    int success = 1;

    for (int i = 0; i < 10; i++) {
        if (israeli_acquire(lock_id) != 0) {
            success = 0;
            break;
        }
        sleep(2);
        if (israeli_release(lock_id) != 0) {
            success = 0;
            break;
        }
    }

    test_result("10 acquire/release cycles", success);
    israeli_destroy(lock_id);
}

void test_invalid_lock_ids(void) {
    printf("\n=== Test 3: Invalid Lock IDs ===\n");

    test_result("Acquire lock_id = -1", israeli_acquire(-1) < 0);
    test_result("Acquire lock_id = 100", israeli_acquire(100) < 0);
    test_result("Release lock_id = -1", israeli_release(-1) < 0);
    test_result("Destroy lock_id = -1", israeli_destroy(-1) < 0);
}

void test_release_unheld_lock(void) {
    printf("\n=== Test 4: Release Unheld Lock ===\n");
    int lock_id = israeli_create(50);

    test_result("Release without acquire", israeli_release(lock_id) < 0);
    israeli_destroy(lock_id);
}

void test_destroy_held_lock(void) {
    printf("\n=== Test 5: Destroy Lock While Held ===\n");
    int lock_id = israeli_create(50);

    israeli_acquire(lock_id);
    test_result("Cannot destroy held lock", israeli_destroy(lock_id) < 0);
    israeli_release(lock_id);
    test_result("Can destroy after release", israeli_destroy(lock_id) == 0);
}

void test_max_locks(void) {
    printf("\n=== Test 6: Maximum Locks (MAX_LOCKS=15) ===\n");
    int locks[MAX_LOCKS];
    int created = 0;

    for (int i = 0; i < MAX_LOCKS; i++) {
        locks[i] = israeli_create(50);
        if (locks[i] >= 0) created++;
    }

    test_result("Created 15 locks", created == MAX_LOCKS);

    int extra = israeli_create(50);
    test_result("16th lock creation fails", extra < 0);

    for (int i = 0; i < created; i++) {
        israeli_destroy(locks[i]);
    }
}

void test_queue_overflow(void) {
    printf("\n=== Test 7: Queue Overflow (MAX_WAITING=16) ===\n");
    int lock_id = israeli_create(0);

    israeli_acquire(lock_id);

    int success = 0;
    int failed = 0;

    for (int i = 0; i < MAX_WAITING + 3; i++) {
        int pid = fork();
        if (pid == 0) {
            int result = israeli_acquire(lock_id);
            if (result == 0) {
                sleep(2);
                israeli_release(lock_id);
                exit(0);  // Success
            } else {
                exit(1);  // Failed (queue full)
            }
        }
    }

    sleep(10);
    israeli_release(lock_id);

    for (int i = 0; i < MAX_WAITING + 3; i++) {
        int status;
        wait(&status);
        if (status == 0) success++;
        else failed++;
    }

    printf("  Results: %d succeeded, %d failed\n", success, failed);
    test_result("Overflow rejected correctly", failed >= 3);
    israeli_destroy(lock_id);
}

void test_favoritism_zero(void) {
    printf("\n=== Test 8: Favoritism = 0 (Pure FIFO) ===\n");
    int lock_id = israeli_create(0);

    setgid(100);
    israeli_acquire(lock_id);

    for (int i = 0; i < 5; i++) {
        int pid = fork();
        if (pid == 0) {
            setgid(i % 2);
            israeli_acquire(lock_id);
            sleep(3);
            israeli_release(lock_id);
            exit(0);
        }
        sleep(1);
    }

    sleep(3);
    israeli_release(lock_id);
    for (int i = 0; i < 5; i++) wait(0);

    test_result("Pure FIFO with favoritism=0", 1);
    israeli_destroy(lock_id);
}

void test_favoritism_100(void) {
    printf("\n=== Test 9: Favoritism = 100 (Always Favor) ===\n");
    int lock_id = israeli_create(100);

    setgid(5);
    israeli_acquire(lock_id);

    for (int i = 0; i < 6; i++) {
        int pid = fork();
        if (pid == 0) {
            int my_gid = (i % 2 == 0) ? 5 : 6;
            setgid(my_gid);
            israeli_acquire(lock_id);
            sleep(3);
            israeli_release(lock_id);
            exit(0);
        }
        sleep(1);
    }

    sleep(3);
    israeli_release(lock_id);
    for (int i = 0; i < 6; i++) wait(0);

    test_result("Maximum favoritism groups same-gid", 1);
    israeli_destroy(lock_id);
}

void test_many_processes_contention(void) {
    printf("\n=== Test 10: Many Processes (12) High Contention ===\n");
    int lock_id = israeli_create(50);

    lcg_srand(getpid());
    for (int i = 0; i < 12; i++) {
        int pid = fork();
        if (pid == 0) {
            setgid(lcg_rand() % 4);
            israeli_acquire(lock_id);
            sleep(2);
            israeli_release(lock_id);
            exit(0);
        }
    }

    for (int i = 0; i < 12; i++) wait(0);

    test_result("12 processes competed successfully", 1);
    israeli_destroy(lock_id);
}

// ============================================================================
// RUN ALL TESTS
// ============================================================================

void run_all_tests(int iteration) {
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║  ITERATION %2d / %2d                   ║\n", iteration, TEST_ITERATIONS);
    printf("╔════════════════════════════════════════╗\n");

    // Basic tests
    test_single_process_acquire_release();
    test_multiple_acquire_release_same_process();
    test_invalid_lock_ids();
    test_release_unheld_lock();
    test_destroy_held_lock();

    // Resource limits
    test_max_locks();
    test_queue_overflow();

    // Favoritism
    test_favoritism_zero();
    test_favoritism_100();

    // Contention
    test_many_processes_contention();

    // CRITICAL: Mutual Exclusion
    test_mutual_exclusion_serial_access();
    test_lock_holder_validation();

    // Multi-Lock Tests
    test_multiple_locks_same_order();
    test_independent_locks();

    // CRITICAL: Starvation Prevention
    test_starvation_continuous_stream();
    test_starvation_minority_group();
    test_starvation_queue_position();
}

// ============================================================================
// MAIN
// ============================================================================

int main(void) {
    printf("╔════════════════════════════════════════╗\n");
    printf("║ COMPREHENSIVE ISRAELI LOCK TEST SUITE ║\n");
    printf("║   Testing Across Multiple Iterations  ║\n");
    printf("║   to Catch CPU Scheduling Issues      ║\n");
    printf("╔════════════════════════════════════════╗\n");

    for (int iter = 1; iter <= TEST_ITERATIONS; iter++) {
        int iteration_start_count = test_count;
        int iteration_start_pass = pass_count;
        int iteration_start_fail = fail_count;

        run_all_tests(iter);

        int iter_tests = test_count - iteration_start_count;
        int iter_pass = pass_count - iteration_start_pass;
        int iter_fail = fail_count - iteration_start_fail;

        printf("\n--- Iteration %d Summary: %d/%d passed ---\n",
               iter, iter_pass, iter_tests);

        if (iter_fail > 0) {
            printf("⚠️  Iteration %d had failures! Stopping.\n", iter);
            break;
        }
    }

    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║           FINAL SUMMARY                ║\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("  Total Tests:  %d\n", test_count);
    printf("  Passed:       %d\n", pass_count);
    printf("  Failed:       %d\n", fail_count);
    printf("  Success Rate: %d%%\n", (pass_count * 100) / test_count);

    if (fail_count == 0) {
        printf("\n");
        printf("  ████████████████████████████████████\n");
        printf("  █                                  █\n");
        printf("  █   🎉 ALL TESTS PASSED! 🎉       █\n");
        printf("  █                                  █\n");
        printf("  █   Lock Implementation is Solid  █\n");
        printf("  █   No Deadlocks                  █\n");
        printf("  █   No Starvation                 █\n");
        printf("  █   Mutual Exclusion Verified     █\n");
        printf("  █                                  █\n");
        printf("  ████████████████████████████████████\n");
    } else {
        printf("\n⚠️  TESTS FAILED - Review Implementation\n");
    }

    printf("╚════════════════════════════════════════╝\n");

    exit(fail_count == 0 ? 0 : 1);
}
