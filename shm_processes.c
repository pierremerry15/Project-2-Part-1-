#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>
#include <sys/wait.h>
#include <semaphore.h>
#include <fcntl.h>      /* for O_CREAT, O_EXCL */
#include <time.h>

/* sleep ranges */
#define MAX_SLEEP_TIME 5     /* Dad + Student: 0–5 seconds */
#define MOM_SLEEP_TIME 10    /* Mom: 0–10 seconds */

/* forward declarations */
void ParentProcess(int *SharedMem, int id);
void StudentProcess(int *SharedMem, int id);
void LovableMomProcess(int *SharedMem, int id);

/* global named semaphore handle */
sem_t *mutex;

/* per‑process random seed for better randomness */
static void seed_rng(int tag)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    unsigned int seed = (unsigned int)(ts.tv_nsec ^ ts.tv_sec ^ getpid() ^ tag);
    srand(seed);
}

int main(int argc, char *argv[])
{
    int ShmID;
    int *ShmPTR;
    pid_t pid;
    int num_parents, num_students, num_moms;
    int status;

    if (argc != 4) {
        printf("Use: %s num_parents num_students num_moms\n", argv[0]);
        exit(1);
    }

    num_parents = atoi(argv[1]);
    num_students = atoi(argv[2]);
    num_moms    = atoi(argv[3]);

    /* 1. shared memory for one int: BankAccount */
    ShmID = shmget(IPC_PRIVATE, sizeof(int), IPC_CREAT | 0666);
    if (ShmID < 0) {
        perror("shmget");
        exit(1);
    }

    ShmPTR = (int *)shmat(ShmID, NULL, 0);
    if (ShmPTR == (void *)-1) {
        perror("shmat");
        exit(1);
    }

    *ShmPTR = 0;  /* initial bank balance */

    /* 2. named POSIX semaphore, initial value 1 */
    mutex = sem_open("/mutex", O_CREAT, 0644, 1);
    if (mutex == SEM_FAILED) {
        perror("sem_open");
        exit(1);
    }

    /* 3. fork Dads */
    for (int i = 0; i < num_parents; i++) {
        pid = fork();
        if (pid == 0) {
            seed_rng(1000 + i);
            ParentProcess(ShmPTR, i + 1);
            exit(0);
        }
    }

    /* 4. fork Students */
    for (int i = 0; i < num_students; i++) {
        pid = fork();
        if (pid == 0) {
            seed_rng(2000 + i);
            StudentProcess(ShmPTR, i + 1);
            exit(0);
        }
    }

    /* 5. fork Moms */
    for (int i = 0; i < num_moms; i++) {
        pid = fork();
        if (pid == 0) {
            seed_rng(3000 + i);
            LovableMomProcess(ShmPTR, i + 1);
            exit(0);
        }
    }

    /* for a real assignment these loops are usually infinite and
       the instructor kills them; here we just wait for children */
    for (int i = 0; i < num_parents + num_students + num_moms; i++) {
        wait(&status);
    }

    sem_close(mutex);
    sem_unlink("/mutex");
    shmdt((void *)ShmPTR);
    shmctl(ShmID, IPC_RMID, NULL);

    return 0;
}

/* Dear Old Dad process */
void ParentProcess(int *SharedMem, int id)
{
    while (1) {
        sleep(rand() % (MAX_SLEEP_TIME + 1));   /* 0–5 seconds */

        sem_wait(mutex);

        int localBalance = *SharedMem;
        printf("Dear Old Dad %d: Attempting to Check Balance\n", id);

        int r = rand() % 100;   /* even/odd decision */

        /* example rule: if even and balance < 100, deposit 0–100 */
        if ((r % 2) == 0 && localBalance < 100) {
            int amount = rand() % 101;          /* 0–100 inclusive */
            localBalance += amount;
            printf("Dear Old Dad %d: Deposits %d / Balance = %d\n",
                   id, amount, localBalance);
        } else {
            printf("Dear Old Dad %d: Thinks Student has enough cash... "
                   "Last Checking Balance = %d\n",
                   id, localBalance);
        }

        *SharedMem = localBalance;

        sem_post(mutex);
    }
}

/* Poor Student process */
void StudentProcess(int *SharedMem, int id)
{
    while (1) {
        sleep(rand() % (MAX_SLEEP_TIME + 1));   /* 0–5 seconds */

        sem_wait(mutex);

        int localBalance = *SharedMem;
        printf("Poor Student %d: Attempting to Check Balance\n", id);

        int r = rand() % 100;

        if ((r % 2) == 0) {
            int need = rand() % 51;             /* 0–50 inclusive */
            printf("Poor Student %d needs %d\n", id, need);

            if (need <= localBalance) {
                localBalance -= need;
                printf("Poor Student %d: Withdraws %d / Balance = %d\n",
                       id, need, localBalance);
            } else {
                printf("Poor Student %d: Not Enough Cash... "
                       "Last Checking Balance = %d\n",
                       id, localBalance);
            }
        } else {
            printf("Poor Student %d: Last Checking Balance = %d\n",
                   id, localBalance);
        }

        *SharedMem = localBalance;

        sem_post(mutex);
    }
}

/* Lovable Mom process */
void LovableMomProcess(int *SharedMem, int id)
{
    while (1) {
        sleep(rand() % (MOM_SLEEP_TIME + 1));   /* 0–10 seconds */

        sem_wait(mutex);

        int localBalance = *SharedMem;
        printf("Lovable Mom %d: Attempting to Check Balance\n", id);

        if (localBalance <= 100) {
            int amount = rand() % 126;          /* 0–125 inclusive */
            localBalance += amount;
            printf("Lovable Mom %d: Deposits %d / Balance = %d\n",
                   id, amount, localBalance);
        } else {
            printf("Lovable Mom %d: Last Checking Balance = %d\n",
                   id, localBalance);
        }

        *SharedMem = localBalance;

        sem_post(mutex);
    }
}

