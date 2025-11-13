#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include <omp.h>
#include "file_reader.h"   // header for reading population data

// --- Health state labels ---
#define HEALTHY 0
#define INFECTED 1
#define IMMUNE 2

// Convert (i, j) ? 1D index
int idx(int i, int j, int N) {
    return i * N + j;
}

// --------------------------------------------------------------
// Function: simulate_once
// Runs one parallel-safe infection simulation
// --------------------------------------------------------------
int simulate_once(int N, float *pop, int R, int REC_TIME, unsigned int *seed) {

    int total_cells = N * N;

    int *state = malloc(total_cells * sizeof(int));
    int *timer = malloc(total_cells * sizeof(int));
    int *next_state = malloc(total_cells * sizeof(int));
    int *next_timer = malloc(total_cells * sizeof(int));

    if (!state || !timer || !next_state || !next_timer) {
        fprintf(stderr, "Memory allocation failed.\n");
        exit(1);
    }

    // Initialize all as healthy
    for (int i = 0; i < total_cells; i++) {
        state[i] = HEALTHY;
        timer[i] = 0;
    }

    // Random patient zero per thread
    int zero = rand_r(seed) % total_cells;
    state[zero] = INFECTED;

    int total_infected = 1;
    int still_infected = 1;

    // --- Main simulation loop ---
    while (still_infected > 0) {

        still_infected = 0;

        // Copy current state and timers
        for (int i = 0; i < total_cells; i++) {
            next_state[i] = state[i];
            next_timer[i] = timer[i];
        }

        // Traverse the grid
        for (int i = 0; i < N; i++) {
            for (int j = 0; j < N; j++) {

                int index = idx(i, j, N);
                if (state[index] != INFECTED) continue;

                // Increase infection timer
                next_timer[index]++;

                // Recovery
                if (next_timer[index] >= REC_TIME) {
                    next_state[index] = IMMUNE;
                    continue;
                }

                // Try to infect neighbors within radius R
                for (int di = -R; di <= R; di++) {
                    for (int dj = -R; dj <= R; dj++) {

                        int dist = abs(di) + abs(dj);
                        if (dist == 0 || dist > R) continue;

                        int ni = i + di;
                        int nj = j + dj;

                        if (ni >= 0 && ni < N && nj >= 0 && nj < N) {
                            int nindex = idx(ni, nj, N);

                            if (state[nindex] == HEALTHY) {

                                // --- Calibrated infection probability (final) ---
                                float prob = pop[nindex] * (1.45f * expf(-0.45f * (float)dist));
                                if (prob > 1.0f) prob = 1.0f;

                                float r = (float)rand_r(seed) / RAND_MAX;

                                if (r < prob) {
                                    next_state[nindex] = INFECTED;
                                    total_infected++;
                                }
                            }
                        }
                    }
                }

                still_infected++;
            }
        }

        // Update state and timer for next iteration
        for (int i = 0; i < total_cells; i++) {
            state[i] = next_state[i];
            timer[i] = next_timer[i];
        }
    }

    // Free memory
    free(state);
    free(timer);
    free(next_state);
    free(next_timer);

    return total_infected;
}

// --------------------------------------------------------------
// Main Function
// --------------------------------------------------------------
int main(int argc, char *argv[]) {

    if (argc != 5) {
        printf("Usage: %s R RECOVERY_TIME MAX_RUNS infile\n", argv[0]);
        return 1;
    }

    int R = atoi(argv[1]);
    int REC_TIME = atoi(argv[2]);
    int MAX_RUNS = atoi(argv[3]);
    char *filename = argv[4];

    // Read population data
    int num_dims = read_num_dims(filename);
    int *dims = read_dims(filename, num_dims);
    float *pop = read_array(filename, dims, num_dims);
    int N = dims[0];

    double start = omp_get_wtime();
    double total_infected = 0.0;

    // --- Parallel simulation ---
    #pragma omp parallel
    {
        unsigned int seed = (unsigned int)time(NULL) ^ omp_get_thread_num();

        #pragma omp for reduction(+:total_infected)
        for (int run = 0; run < MAX_RUNS; run++) {
            total_infected += simulate_once(N, pop, R, REC_TIME, &seed);
        }
    }

    double end = omp_get_wtime();
    double avg_infected = total_infected / MAX_RUNS;

    printf("AVERAGE CELLS INFECTED: %.4f\n", avg_infected);
    printf("TOTAL TIME TAKEN: %.6f seconds\n", end - start);

    free(dims);
    free(pop);

    return 0;
}
