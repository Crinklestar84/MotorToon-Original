/* Parts of player.c that game/r/wheels.c uses too */
s32 air_force(Car *car);                    /* what the air does to a car */
s32 slow_wheels(const Car *car);
void engine_step(Car *car);                 /* engine, gears and brakes: what the wheels do */
void axle_forces(const Car *car);
void give_speeds(const Car *car);
void front_wheels(Car *car);                /* how far the front wheels are drawn turned */
void revs_step(Car *car, int rolling);
