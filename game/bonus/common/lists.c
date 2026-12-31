/* Bonus games: the things on the field, in lists. Each list begins with an entry of its own; free entries wait on a pile. */
#include "bonus_game.h"
void actors_begin(void) {
    for (int i = 0; i < 300; i++) actors_free[i] = &actors[i];
    actors_left = 299;
}
Actor *list_new(void) {
    Actor *l = actors_free[actors_left--];
    l->next = 0; l->before = l; l->last = l; l->number = actor_numbers++;
    return l;
}
Actor *actor_add(Actor *list) {
    if (actors_left < 0) return 0;
    Actor *a = actors_free[actors_left--], *last = list->last;
    a->number = actor_numbers++;
    last->next = a; a->list = list; a->next = 0; a->before = last; list->last = a;
    return a;
}
void actor_remove(Actor *a) {
    Actor *next = a->next, *before = a->before;
    actors_free[++actors_left] = a;
    if (next) next->before = before; else a->list->last = before;
    before->next = next;
}
