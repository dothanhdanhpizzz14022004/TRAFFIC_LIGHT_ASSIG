#ifndef TRAFFIC_LIGHT_H
#define TRAFFIC_LIGHT_H

typedef enum {
    LAMP_OFF,
    LAMP_GREEN,
    LAMP_YELLOW,
    LAMP_RED
} Lamp;

void traffic_show(Lamp road1, Lamp road2);

#endif
