/* Host simulator: build/petcare_sim simulate --hours 24 [--fault KIND@HOURS ...] */
#include <stdio.h>

#include "cli.h"

int main(int argc, char **argv)
{
    return pc_sim_cli_main(argc, argv, stdout, stderr);
}
