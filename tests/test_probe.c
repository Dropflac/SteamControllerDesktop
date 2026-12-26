/* No HID handles, no system input. Exercise the real summary code. */
#define main puckprobe_entry
#include "../tools/PuckProbe.c"
#undef main

int main(void) {
    if(!freopen("build/test_probe.txt","w",stdout)) return 1;
    started=GetTickCount64();
    nPorts=1;
    ports[0].live=1;
    add(&ports[0].stats,(Sample){.buttons=1,.rt=32767});
    show();
    puts("     1ms HID[0] readError=1167 bytes=0");
    end_read(&ports[0]);
    show();
    return fclose(stdout)!=0;
}
