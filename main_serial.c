#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>

// --- Function declarations from file_reader.c ---
int read_num_dims(const char *filename);
int *read_dims(const char *filename, int num_dims);
float *read_array(const char *filename, const int *dims, int num_dims);
int write_to_output_file(const char *filename, float *output, int *dims, int num_dims);
int product(const int *dims, int num_dims);

// --- Health state labels ---
#define HEALTHY 0
#define INFECTED 1
#define IMMUNE 2

// Convert 2D (i, j) coordinates to 1D index
int idx(int i, int j, int N) {
    return i * N + j;
}

// --------------------------------------------------------------
// Function: simulate_once
// Runs one infection simulation
// --------------------------------------------------------------
int simulate_once(int N, float *pop, int R, int REC_TIME) {

    int total_cells = N * N;

    // Allocate memory
    int *state = malloc(total_cells * sizeof(int));
    int *timer = malloc(total_cells * sizeof(int));
    int *next_state = malloc(total_cells * sizeof(int));
    int *next_timer = malloc(total_cells * sizeof(int));

    // Initialize all as healthy
    for (int i = 0; i < total_cells; i++) {
        state[i] = HEALTHY;
        timer[i] = 0;
    }

    // Randomly select a patient zero
    int zero = rand() % total_cells;
    state[zero] = INFECTED;

    int total_infected = 1;
    int still_infected = 1;

    // --- Simulation loop ---
    while (still_infected > 0) {

        still_infected = 0;

        // Copy state
        for (int i = 0; i < total_cells; i++) {
            next_state[i] = state[i];
            next_timer[i] = timer[i];
        }

        // Iterate over the grid
        for (int i = 0; i < N; i++) {
            for (int j = 0; j < N; j++) {

                int index = idx(i, j, N);

                if (state[index] == INFECTED) {

                    // Increment infection timer
                    next_timer[index]++;

                    // Recover if time exceeded
                    if (next_timer[index] >= REC_TIME) {
                        next_state[index] = IMMUNE;
                        continue;
                    }

                    // Infect neighbors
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

                                    float r = (float)rand() / RAND_MAX;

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
        }

        // Update state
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

    // Timing
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    srand(time(NULL));

    double total_infected = 0.0;

    for (int run = 0; run < MAX_RUNS; run++) {
        total_infected += simulate_once(N, pop, R, REC_TIME);
    }

    double avg_infected = total_infected / MAX_RUNS;

    clock_gettime(CLOCK_MONOTONIC, &end);
    double elapsed = (end.tv_sec - start.tv_sec) +
                     (end.tv_nsec - start.tv_nsec) / 1e9;

    printf("AVERAGE CELLS INFECTED: %.4f\n", avg_infected);
    printf("TOTAL TIME TAKEN: %.6f seconds\n", elapsed);

    free(dims);
    free(pop);

    return 0;
}
