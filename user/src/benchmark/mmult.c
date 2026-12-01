#include "types.h"
#include "fs.h"
#include "sched.h"
#include "stat.h"
#include "user.h"
#include "benchreport.h"

int main(int argc, char *argv[])
{
	bench_init(&argc, argv);
	if (argc != 2) {
		printf(2, "Usage: %s <matrix_size> \n", argv[0]);
		return 1;
	}

	int matrix_size = atoi(argv[1]);

	uint *matrix_a = (uint *)malloc(matrix_size * matrix_size * sizeof(uint));
	uint *matrix_b = (uint *)malloc(matrix_size * matrix_size * sizeof(uint));
	uint *matrix_c = (uint *)malloc(matrix_size * matrix_size * sizeof(uint));
	memset(matrix_c, 0, matrix_size * matrix_size * sizeof(uint));

	for (int m = 0; m < matrix_size * matrix_size; m++) {
		matrix_a[m] = m;
		matrix_b[m] = m;
	}

	// Matrix multiplication with defined unsigned wraparound for large inputs.

	for (int i = 0; i < matrix_size; i++) {
		for (int k = 0; k < matrix_size; k++) {
			for (int j = 0; j < matrix_size; j++) {
				matrix_c[i + j * matrix_size] +=
						matrix_a[i + k * matrix_size] *
					matrix_b[k + j * matrix_size];
			}
		}
	}
	free(matrix_a);
	free(matrix_b);
	free(matrix_c);
	bench_complete();
	exit();
}
