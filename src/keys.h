#ifndef DESKTOP_KEYS_H
#define DESKTOP_KEYS_H
#include "core.h"
#include <wchar.h>

enum { KEY_SHIFT=65536,KEY_LANG,KEY_CAPS,KEY_SPACE,KEY_ERASE,KEY_ENTER,
       KEY_TAB,KEY_LEFT,KEY_RIGHT,KEY_PASTE,KEY_POSITION };
enum { KEY_ROWS=5,KEY_UNITS=56 };
typedef struct {
    bool open,ru,shift,caps,top,flash;
    int row,col;
} KeyView;
typedef struct {
    KeyView view;
    uint32_t previous,direction;
    uint64_t repeatAt,moveAt,flashUntil;
    bool started,armed,trigger,leftTrigger;
    int anchor;
} KeyBoard;
typedef struct { bool consumes; int code; } KeyOutput;
int key_columns(int row);
int key_edge(int row,int col);
int key_value(KeyView view,int row,int col);
void keys_open(KeyBoard *k);
KeyOutput keys_step(KeyBoard *k,Sample s,uint64_t now);
#endif
