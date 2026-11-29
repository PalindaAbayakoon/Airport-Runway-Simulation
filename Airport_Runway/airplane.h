#pragma once
#ifndef AIRPLANE_H
#define AIRPLANE_H

// Draws one airplane at the origin with its nose pointing towards +Z.
// propAngle  : propeller rotation
// gearDown   : landing gear extended
// headlights : landing lights + light cones
// livery     : colour scheme 0..3
// enginesOn  : blinking anti-collision beacon
void drawAirplane(float propAngle, bool gearDown, bool headlights, int livery, bool enginesOn);

#endif
