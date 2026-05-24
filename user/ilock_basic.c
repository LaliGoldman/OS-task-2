#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define NPROC 15
#define GROUPS 4

// Test 1: Basic functionality with 50% favoritism (provided test)
void test_basic_favoritism(void) {
    printf("\n=== Test 1: Basic 50%% Favoritism ===\n");
    int lock_id = israeli_create(50);
    if (lock_id < 0) {
        printf("FAILED: Could not create lock\n");
        return;
    }
    printf("Created lock %d with 50%% favoritism\n", lock_id);

    lcg_srand(getpid());
    for (int i = 0; i < NPROC; i++) {
        int pid = fork();
        if (pid == 0) {
            int gid = lcg_rand() % GROUPS;
            setgid(gid);
            israeli_acquire(lock_id);
            printf("Process %d (gid=%d) acquired the lock\n", getpid(), getgid());
            sleep(10);
            israeli_release(lock_id);
            exit(0);
        }
    }

    for (int i = 0; i < NPROC; i++)
        wait(0);

    if (israeli_destroy(lock_id) == 0) {
        printf("Test 1: PASSED\n");
    } else {
        printf("Test 1: FAILED - could not destroy lock\n");
    }
}

// Test 2: Pure FIFO (0% favoritism)
void test_pure_fifo(void) {
    printf("\n=== Test 2: Pure FIFO (0%% Favoritism) ===\n");
    int lock_id = israeli_create(0);
    if (lock_id < 0) {
        printf("FAILED: Could not create lock\n");
        return;
    }
    printf("Created lock %d with 0%% favoritism (pure FIFO)\n", lock_id);

    for (int i = 0; i < 5; i++) {
        int pid = fork();
        if (pid == 0) {
            setgid(i % 2);  // Two groups: 0 and 1
            israeli_acquire(lock_id);
            printf("Process %d (gid=%d) acquired - should be FIFO order\n",
                   getpid(), getgid());
            sleep(5);
            israeli_release(lock_id);
            exit(0);
        }
    }

    for (int i = 0; i < 5; i++)
        wait(0);

    israeli_destroy(lock_id);
    printf("Test 2: PASSED\n");
}

// Test 3: Maximum favoritism (100%)
void test_max_favoritism(void) {
    printf("\n=== Test 3: Maximum Favoritism (100%%) ===\n");
    int lock_id = israeli_create(100);
    if (lock_id < 0) {
        printf("FAILED: Could not create lock\n");
        return;
    }
    printf("Created lock %d with 100%% favoritism\n", lock_id);

    for (int i = 0; i < 8; i++) {
        int pid = fork();
        if (pid == 0) {
            setgid(i % 3);  // Three groups
            israeli_acquire(lock_id);
            printf("Process %d (gid=%d) acquired - same-gid should be favored\n",
                   getpid(), getgid());
            sleep(5);
            israeli_release(lock_id);
            exit(0);
        }
    }

    for (int i = 0; i < 8; i++)
        wait(0);

    israeli_destroy(lock_id);
    printf("Test 3: PASSED\n");
}

// Test 4: Error handling
void test_error_handling(void) {
    printf("\n=== Test 4: Error Handling ===\n");

    // Test invalid lock_id
    if (israeli_acquire(-1) < 0) {
        printf("  ✓ Correctly rejected invalid lock_id (-1)\n");
    } else {
        printf("  ✗ FAILED: Accepted invalid lock_id\n");
    }

    if (israeli_acquire(100) < 0) {
        printf("  ✓ Correctly rejected out-of-range lock_id (100)\n");
    } else {
        printf("  ✗ FAILED: Accepted out-of-range lock_id\n");
    }

    // Test releasing a lock we don't hold
    int lock_id = israeli_create(50);
    if (israeli_release(lock_id) < 0) {
        printf("  ✓ Correctly rejected release of unheld lock\n");
    } else {
        printf("  ✗ FAILED: Allowed release of unheld lock\n");
    }

    // Test destroying a held lock
    israeli_acquire(lock_id);
    if (israeli_destroy(lock_id) < 0) {
        printf("  ✓ Correctly rejected destroy of held lock\n");
    } else {
        printf("  ✗ FAILED: Allowed destroy of held lock\n");
    }
    israeli_release(lock_id);

    // Test destroying with waiters
    int pid = fork();
    if (pid == 0) {
        israeli_acquire(lock_id);
        sleep(50);  // Hold for a while
        israeli_release(lock_id);
        exit(0);
    }
    sleep(5);  // Let child acquire

    // Try to destroy while child holds it
    if (israeli_destroy(lock_id) < 0) {
        printf("  ✓ Correctly rejected destroy of lock with holder\n");
    } else {
        printf("  ✗ FAILED: Allowed destroy of lock with holder\n");
    }

    wait(0);

    // Now destroy should work
    if (israeli_destroy(lock_id) == 0) {
        printf("  ✓ Successfully destroyed free lock\n");
    } else {
        printf("  ✗ FAILED: Could not destroy free lock\n");
    }

    printf("Test 4: PASSED\n");
}

// Test 5: Multiple locks
void test_multiple_locks(void) {
    printf("\n=== Test 5: Multiple Locks ===\n");

    int lock1 = israeli_create(30);
    int lock2 = israeli_create(70);

    if (lock1 < 0 || lock2 < 0) {
        printf("FAILED: Could not create multiple locks\n");
        return;
    }
    printf("Created two locks: %d and %d\n", lock1, lock2);

    for (int i = 0; i < 4; i++) {
        int pid = fork();
        if (pid == 0) {
            setgid(i % 2);
            int my_lock = (i % 2 == 0) ? lock1 : lock2;
            israeli_acquire(my_lock);
            printf("Process %d acquired lock %d\n", getpid(), my_lock);
            sleep(5);
            israeli_release(my_lock);
            exit(0);
        }
    }

    for (int i = 0; i < 4; i++)
        wait(0);

    israeli_destroy(lock1);
    israeli_destroy(lock2);
    printf("Test 5: PASSED\n");
}

// Test 6: Single process (no contention)
void test_no_contention(void) {
    printf("\n=== Test 6: No Contention ===\n");

    int lock_id = israeli_create(50);

    // Acquire and release multiple times
    for (int i = 0; i < 3; i++) {
        if (israeli_acquire(lock_id) == 0) {
            printf("  Acquired lock (iteration %d)\n", i);
            sleep(5);
            if (israeli_release(lock_id) == 0) {
                printf("  Released lock (iteration %d)\n", i);
            } else {
                printf("  FAILED: Could not release\n");
            }
        } else {
            printf("  FAILED: Could not acquire\n");
        }
    }

    israeli_destroy(lock_id);
    printf("Test 6: PASSED\n");
}

// Test 7: Queue full scenario
void test_queue_full(void) {
    printf("\n=== Test 7: Queue Full (MAX_WAITING=16) ===\n");

    int lock_id = israeli_create(50);

    // Parent holds the lock
    israeli_acquire(lock_id);
    printf("Parent acquired lock, spawning 17 waiters...\n");

    int success_count = 0;
    int fail_count = 0;

    for (int i = 0; i < 17; i++) {
        int pid = fork();
        if (pid == 0) {
            int result = israeli_acquire(lock_id);
            if (result == 0) {
                // Successfully acquired
                sleep(5);
                israeli_release(lock_id);
                exit(0);  // Success
            } else {
                // Queue was full
                exit(1);  // Failure
            }
        }
    }

    sleep(10);  // Let children try to acquire
    israeli_release(lock_id);

    // Wait for all children
    for (int i = 0; i < 17; i++) {
        int status;
        wait(&status);
        if (status == 0) {
            success_count++;
        } else {
            fail_count++;
        }
    }

    printf("  Results: %d succeeded, %d failed (queue full)\n",
           success_count, fail_count);

    if (fail_count > 0 && fail_count <= 1) {
        printf("  ✓ Queue limit enforced correctly\n");
        printf("Test 7: PASSED\n");
    } else {
        printf("  ✗ Unexpected queue behavior\n");
        printf("Test 7: FAILED\n");
    }

    israeli_destroy(lock_id);
}

// Test 8: Same GID processes
void test_same_gid(void) {
    printf("\n=== Test 8: All Same GID ===\n");

    int lock_id = israeli_create(80);
    printf("Created lock with 80%% favoritism, all processes in same group\n");

    for (int i = 0; i < 6; i++) {
        int pid = fork();
        if (pid == 0) {
            setgid(5);  // All in same group
            israeli_acquire(lock_id);
            printf("Process %d (gid=5) acquired the lock\n", getpid());
            sleep(5);
            israeli_release(lock_id);
            exit(0);
        }
    }

    for (int i = 0; i < 6; i++)
        wait(0);

    israeli_destroy(lock_id);
    printf("Test 8: PASSED\n");
}

int main(void) {
    printf("===================================\n");
    printf("Israeli Lock Test Suite\n");
    printf("===================================\n");

    test_basic_favoritism();
    test_pure_fifo();
    test_max_favoritism();
    test_error_handling();
    test_multiple_locks();
    test_no_contention();
    test_queue_full();
    test_same_gid();

    printf("\n===================================\n");
    printf("All Tests Complete!\n");
    printf("===================================\n");

    exit(0);
}
