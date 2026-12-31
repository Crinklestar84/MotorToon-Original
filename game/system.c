/* Object lists and controllers */
#include "game.h"

static void push(Node **list, Node *n) { n->next = *list; if (*list) (*list)->prev = n; *list = n; }

Node *pool_take(void) {
    Node *n = pool_free;
    if (!n) return 0;
    pool_free = n->next; n->prev = 0;
    push(&pool_used, n);
    return n;
}

void pool_release(Node *n) {
    if (n->prev) n->prev->next = n->next; else pool_used = n->next;
    if (n->next) n->next->prev = n->prev;
    n->prev = 0;
    push(&pool_free, n);
}

/* What is plugged into a port, and where its data starts; 0 when nothing answers */
const PadType *pad_type(s32 port, u8 **data) {
    u8 *p = pad_data[port].b;
    if (p[0]) return 0;
    p++;
    if (*p == 0x80) { if (*++p) return 0; p++; }             /* a multitap: its first controller follows */
    *data = p + 1;
    return &pad_types[*p >> 4];
}

s32 mode_below_3(void) { return race_state.stage < 3; }
s32 mode_is_3(void) { return race_state.stage == 3; }
s32 mode_from_4(void) { return race_state.stage >= 4; }
s32 is_replay(void) { return play_kind == 2 || play_kind == 3; }
