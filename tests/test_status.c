#include <assert.h>
#include <stdio.h>
#include "status_events.h"

int main(void) {
    StatusEvents events={0};
    assert(!owner_changed(&events,CONTROL_APP));
    assert(!owner_changed(&events,CONTROL_UNKNOWN));
    assert(owner_changed(&events,CONTROL_STEAM));
    assert(!owner_changed(&events,CONTROL_STEAM));
    assert(!owner_changed(&events,CONTROL_UNKNOWN));
    assert(owner_changed(&events,CONTROL_APP));
    const unsigned levels[]={100,21,20,20,21,20,12,10,9,11,10,5,4,0,6,5};
    for(size_t j=0;j<sizeof levels/sizeof *levels;j++) {
        assert(!low_alert(&events,(Battery){0}));
        bool fired=low_alert(&events,(Battery){ON_BATTERY,(uint8_t)levels[j]});
        assert(fired==(j==2 || j==7 || j==11));
    }
    assert(!low_alert(&events,(Battery){CHARGING,3}));
    assert(low_alert(&events,(Battery){ON_BATTERY,2}));
    assert(!low_alert(&events,(Battery){ON_BATTERY,1}));
    assert(!low_alert(&events,(Battery){CHARGED,100}));
    assert(low_alert(&events,(Battery){ON_BATTERY,7}));
    assert(!low_alert(&events,(Battery){ON_BATTERY,24}));
    assert(low_alert(&events,(Battery){ON_BATTERY,18}));
    assert(release_due(5000,0) && release_due(5000,6000));
    assert(!release_due(5000,5000) && !release_due(5000,3561) && release_due(5000,3560));
    puts("PASS: battery thresholds, hysteresis, charging, handoff and release schedule");
}
