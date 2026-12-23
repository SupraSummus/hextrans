// Included into simmain.cc by run.py, in the hex engine and in upstream alike:
// generates the world that BALANCE describes and prints it, one object a line.
// BALANCE_HEX is defined for the hex engine.
#include <unistd.h>
#include "simfab.h"
#include "ground/grund.h"
#include "obj/gebaeude.h"
#include "obj/way/strasse.h"
#include "utils/simrandom.h"
#include "world/simcity.h"

static void balance_dump(karte_t *w)
{
	printf("locality %d\n", (int)koord::locality_factor);
	for(  stadt_t *c : w->get_cities()  ) {
		printf("city %d %d %d\n", c->get_center().x, c->get_center().y, (int)c->get_einwohner());
	}
	for(  int y = 0;  y < w->get_size().y;  y++  ) {
		for(  int x = 0;  x < w->get_size().x;  x++  ) {
			const grund_t *gr = w->lookup_kartenboden(koord(x, y));
			if(  !gr  ||  gr->is_water()  ) {
				continue;
			}
			printf("land %d %d %d\n", x, y, (int)gr->get_hoehe());
			if(  const weg_t *road = gr->get_weg(road_wt)  ) {
				printf("road %d %d %d\n", x, y, (int)road->hat_gehweg());
			}
			if(  gebaeude_t *gb = gr->find<gebaeude_t>()  ) {
				const koord first = gb->get_first_tile()->get_pos().get_2d();
				int town = -1, i = 0;
				for(  stadt_t *c : w->get_cities()  ) {
					if(  c == gb->get_stadt()  ) {
						town = i;
					}
					i++;
				}
				if(  town >= 0  ) {
					printf("house %d %d %d %d %d %d\n", x, y, first.x, first.y, town, gb->get_passagier_level());
				}
			}
		}
	}
	for(  fabrik_t *f : w->get_fab_list()  ) {
		printf("factory %d %d\n", f->get_pos().x, f->get_pos().y);
		for(  koord k : f->get_consumer()  ) {
			printf("link %d %d %d %d\n", f->get_pos().x, f->get_pos().y, k.x, k.y);
		}
	}
	puts("end");
}


// BALANCE = "SIDE SEED CITIES CITIZENS FACTORIES YEAR"
static bool balance_setup(settings_t &sets)
{
	const char *arg = getenv("BALANCE");
	int side, seed, cities, citizens, factories, year;
	if(  !arg  ||  sscanf(arg, "%d %d %d %d %d %d", &side, &seed, &cities, &citizens, &factories, &year) != 6  ) {
		return false;
	}
	sets = env_t::default_settings;
	sets.set_default_climates();
	sets.set_size(side, side);
#ifdef BALANCE_HEX
	sets.set_size_d(side);
	sets.set_map_number(seed);
	setsimrand(seed);
#else
	// upstream has no setter: the third member, after size_x and size_y
	((sint32 *)&sets)[2] = seed;
	if(  sets.get_map_number() != seed  ) {
		dbg->fatal("balance_setup()", "the map number is no longer the third member of settings_t");
	}
	setsimrand(seed, seed); // the second one is for the terrain noise
#endif
	sets.set_city_count(cities);
	sets.set_mean_citizen_count(citizens);
	sets.set_factory_count(factories);
	sets.set_starting_year(year);
	sets.set_use_timeline(1);
	return true;
}
