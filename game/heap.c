/* The sound player's own memory: pieces of one room, taken and given back.
   Each piece starts with a head; while it is free a second head behind it makes it part of the list of free pieces. */
#include "game.h"
enum { TAKEN = 0x45, SMALLEST = 2 * sizeof(HeapPiece) };

/* ---- the list of free pieces ---- */
void heap_free_add(Heap *h, HeapPiece *p) {
    p->next = h->free; if (p->next) p->next->before = p;
    p->before = 0; p->taken = 0; h->free = p;
}
void heap_free_remove(Heap *h, HeapPiece *p) {
    if (p->before) p->before->next = p->next; else h->free = p->next;
    if (p->next) p->next->before = p->before;
}
s32 heap_fits(const HeapPiece *p, u32 size) { return p && !p->taken && (u32)p->size >= size; }

void heap_start(Heap *h, u8 *room, s32 size) {
    HeapPiece *p;
    while ((size_t)room & 3) { room++; size--; }
    size = size / 4 * 4;
    h->first = p = (HeapPiece *)room; h->free = p + 1; h->size = size;
    for (int i = 0; i < 2; i++) { p[i].next = p[i].before = 0; p[i].size = size; p[i].taken = 0; }
}
/* makes one of a free piece and the one behind it */
void heap_join(Heap *h, HeapPiece *p) {
    HeapPiece *n;
    if (!p) return;
    n = p->next;
    p->next = n->next; if (p->next) p->next->before = p;
    p->size += n->size;
    if (heap_fits(n, 0)) heap_free_remove(h, n + 1);
    if (heap_fits(p, 0)) p[1].size = p->size;
}
/* what is left behind a piece becomes free, if it is worth it */
void heap_cut(Heap *h, HeapPiece *p, s32 size) {
    s32 left = p->size - size; HeapPiece *n = (HeapPiece *)((u8 *)p + size);
    if ((u32)left < SMALLEST) return;
    n->next = p->next; if (n->next) n->next->before = n;
    n->before = p; n->size = left; n->taken = 0;
    p->next = n; p->size = size;
    n[1].size = left; heap_free_add(h, n + 1);
    if (heap_fits(n->next, 0)) heap_join(h, n);
}
void *heap_take(Heap *h, s32 size) {
    HeapPiece *p; u32 n = ((u32)size + sizeof(HeapPiece) + 3) & ~3u;
    if (n < SMALLEST) n = SMALLEST;
    heap_wanted = n;
    for (p = h->free; p && !heap_fits(p, n); p = p->next) {}
    if (!p) return 0;
    p[-1].taken = TAKEN; heap_free_remove(h, p); heap_cut(h, p - 1, (s32)n);
    return p;
}
void heap_give(Heap *h, void *what) {
    HeapPiece *p = (HeapPiece *)what - 1;
    if (!what || p->taken != TAKEN) return;
    p->taken = 0; p[1].size = p->size; heap_free_add(h, p + 1);
    if (heap_fits(p->next, 0)) heap_join(h, p);
    if (heap_fits(p->before, 0)) heap_join(h, p->before);
}
void sound_memory_start(void *room, s32 size) { heap_start(&sound_heap, room, size); }
void *sound_take(s32 size) { return heap_take(&sound_heap, size); }
void sound_give(void *what) { heap_give(&sound_heap, what); }
