/*
 * Multilevel Queue Scheduling (MLQ)
 * ----------------------------------
 * Three queues with fixed priority (non-preemptive between queues):
 *   Queue 0 (Highest) : Round Robin  (System processes)
 *   Queue 1 (Medium)  : Round Robin  (Interactive processes)
 *   Queue 2 (Lowest)  : FCFS         (Batch processes)
 *
 * Compile : gcc mlq_scheduling.c -o mlq
 * Run     : ./mlq
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PROC  50
#define MAX_QUEUES 3

/* ───────── Data structures ───────── */

typedef struct {
    char   pid[10];
    int    arrival;
    int    burst;
    int    remaining;
    int    queue;       /* 0 = system, 1 = interactive, 2 = batch */
    int    finish;
    int    turnaround;
    int    waiting;
    int    started;     /* flag: has it started? */
    int    done;
} Process;

typedef struct {
    int idx[MAX_PROC];  /* indices into proc[] */
    int front, rear, size;
} Queue;

/* ───────── Queue helpers ───────── */

void q_init(Queue *q) { q->front = q->rear = q->size = 0; }

int  q_empty(Queue *q) { return q->size == 0; }

void q_push(Queue *q, int v) {
    q->idx[q->rear] = v;
    q->rear = (q->rear + 1) % MAX_PROC;
    q->size++;
}

int q_pop(Queue *q) {
    int v = q->idx[q->front];
    q->front = (q->front + 1) % MAX_PROC;
    q->size--;
    return v;
}

int q_peek(Queue *q) { return q->idx[q->front]; }

/* ───────── Globals ───────── */

Process proc[MAX_PROC];
int     n = 0;           /* total processes */
int     quantum[MAX_QUEUES]; /* time quanta for each queue */

/* Gantt chart entry */
typedef struct { char pid[10]; int start, end; int queue; } GEntry;
GEntry gantt[MAX_PROC * 20];
int    gCnt = 0;

/* ───────── Input ───────── */

void input_processes() {
    printf("\n=== Multilevel Queue Scheduling ===\n");
    printf("Queues:\n");
    printf("  0 -> System      (Round Robin)\n");
    printf("  1 -> Interactive (Round Robin)\n");
    printf("  2 -> Batch       (FCFS)\n\n");

    printf("Enter time quantum for Queue 0 (System)     : ");
    scanf("%d", &quantum[0]);
    printf("Enter time quantum for Queue 1 (Interactive): ");
    scanf("%d", &quantum[1]);
    quantum[2] = 9999; /* FCFS = very large quantum */

    printf("\nEnter number of processes: ");
    scanf("%d", &n);

    printf("\nFor each process enter: PID  ArrivalTime  BurstTime  Queue(0/1/2)\n");
    for (int i = 0; i < n; i++) {
        printf("Process %d: ", i + 1);
        scanf("%s %d %d %d",
              proc[i].pid,
              &proc[i].arrival,
              &proc[i].burst,
              &proc[i].queue);
        proc[i].remaining  = proc[i].burst;
        proc[i].done       = 0;
        proc[i].started    = 0;
        proc[i].finish     = 0;
        proc[i].turnaround = 0;
        proc[i].waiting    = 0;

        if (proc[i].queue < 0 || proc[i].queue > 2) {
            printf("  Invalid queue — defaulting to Queue 2 (Batch)\n");
            proc[i].queue = 2;
        }
    }
}

/* ───────── Scheduler ───────── */

void schedule() {
    Queue  queues[MAX_QUEUES];
    for (int q = 0; q < MAX_QUEUES; q++) q_init(&queues[q]);

    int time = 0, done = 0;
    int enqueued[MAX_PROC];
    memset(enqueued, 0, sizeof(enqueued));

    /* Enqueue processes that arrive at time 0 */
    for (int i = 0; i < n; i++) {
        if (proc[i].arrival == 0) {
            q_push(&queues[proc[i].queue], i);
            enqueued[i] = 1;
        }
    }

    while (done < n) {
        /* Find highest-priority non-empty queue */
        int chosen_q = -1;
        for (int q = 0; q < MAX_QUEUES; q++) {
            if (!q_empty(&queues[q])) { chosen_q = q; break; }
        }

        if (chosen_q == -1) {
            /* CPU idle — advance to next arrival */
            int next = -1;
            for (int i = 0; i < n; i++) {
                if (!enqueued[i] && !proc[i].done) {
                    if (next == -1 || proc[i].arrival < proc[next].arrival)
                        next = i;
                }
            }
            if (next == -1) break; /* shouldn't happen */
            time = proc[next].arrival;

            /* Enqueue all arrivals up to new time */
            for (int i = 0; i < n; i++) {
                if (!enqueued[i] && !proc[i].done && proc[i].arrival <= time) {
                    q_push(&queues[proc[i].queue], i);
                    enqueued[i] = 1;
                }
            }
            continue;
        }

        int idx = q_pop(&queues[chosen_q]);
        Process *p = &proc[idx];

        if (!p->started) { p->started = 1; }

        int tq  = quantum[chosen_q];
        int run = (p->remaining < tq) ? p->remaining : tq;

        /* Record Gantt entry */
        gantt[gCnt].start = time;
        gantt[gCnt].end   = time + run;
        gantt[gCnt].queue = chosen_q;
        strcpy(gantt[gCnt].pid, p->pid);
        gCnt++;

        time         += run;
        p->remaining -= run;

        /* Enqueue new arrivals during this time slice */
        for (int i = 0; i < n; i++) {
            if (!enqueued[i] && proc[i].arrival <= time) {
                q_push(&queues[proc[i].queue], i);
                enqueued[i] = 1;
            }
        }

        if (p->remaining == 0) {
            p->done       = 1;
            p->finish     = time;
            p->turnaround = p->finish - p->arrival;
            p->waiting    = p->turnaround - p->burst;
            done++;
        } else {
            /* Re-enqueue for next time slice (Round Robin) */
            q_push(&queues[chosen_q], idx);
        }
    }
}

/* ───────── Output ───────── */

void print_gantt() {
    printf("\n--- Gantt Chart ---\n|");
    for (int i = 0; i < gCnt; i++)
        printf(" %-4s |", gantt[i].pid);
    printf("\n");

    /* Time markers */
    printf("%d", gantt[0].start);
    for (int i = 0; i < gCnt; i++) {
        int w = 7; /* width of " PID |" */
        for (int s = 0; s < w - 1; s++) printf(" ");
        printf("%d", gantt[i].end);
    }
    printf("\n");
}

void print_results() {
    printf("\n--- Process Results ---\n");
    printf("%-8s %-7s %-7s %-7s %-10s %-11s %-8s\n",
           "PID", "Queue", "Arrive", "Burst", "Finish", "Turnaround", "Waiting");
    printf("%-8s %-7s %-7s %-7s %-10s %-11s %-8s\n",
           "---", "-----", "------", "-----", "------", "----------", "-------");

    float total_tat = 0, total_wt = 0;
    for (int i = 0; i < n; i++) {
        printf("%-8s %-7d %-7d %-7d %-10d %-11d %-8d\n",
               proc[i].pid, proc[i].queue, proc[i].arrival,
               proc[i].burst, proc[i].finish,
               proc[i].turnaround, proc[i].waiting);
        total_tat += proc[i].turnaround;
        total_wt  += proc[i].waiting;
    }

    printf("\nAverage Turnaround Time : %.2f\n", total_tat / n);
    printf("Average Waiting Time    : %.2f\n",   total_wt  / n);
}

/* ───────── Main ───────── */

int main() {
    input_processes();
    schedule();
    print_gantt();
    print_results();
    return 0;
}