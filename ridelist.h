//things that can pass through the wave on the end screen
#ifndef RIDELIST_H
#define RIDELIST_H

typedef enum {
  RIDE_GALLOP,
  RIDE_FLOAT,
  RIDE_SPIN
} RideMove;

typedef struct {
  const char *path;
  int facesRight;
  RideMove move;
} Rider;

// missing files are skipped
static const Rider RIDE_LIST[] = {
  { "assets/horse.png",  0, RIDE_GALLOP },
  { "assets/viru.png",     1, RIDE_SPIN   },
  { "assets/gift.png",     2, RIDE_FLOAT   }
};

#define RIDE_LIST_COUNT (sizeof(RIDE_LIST) / sizeof(RIDE_LIST[0]))

#endif
