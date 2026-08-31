#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "mod_mrf.h"

int main(void) {
    printf("Running mod_mrf initial scaffolding test...\n");
    assert(strcmp(MRF_EVENT_CHARGING, "mrf::charging_event") == 0);
    assert(1 == 1);
    printf("PASSED: Initial scaffolding test.\n");
    return 0;
}
