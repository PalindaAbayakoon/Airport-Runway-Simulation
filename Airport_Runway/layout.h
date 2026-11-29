#pragma once
#ifndef LAYOUT_H
#define LAYOUT_H

// =====================================================================
//  AIRPORT LAYOUT CONSTANTS (world units, Y is up)
//  Runway runs North-South along the Z axis. Planes take off and land
//  towards +Z. The terminal side (apron, gates, hangars) is East (+X).
// =====================================================================

// Runway
const float RUNWAY_HALF_WIDTH = 20.0f;
const float RUNWAY_Z_START = -170.0f;   // landing threshold (south end)
const float RUNWAY_Z_END = 170.0f;   // far end (north end)
const float TOUCHDOWN_Z = -125.0f;   // where landing planes touch the ground

// Parallel taxiway and connectors
const float TAXIWAY_X = 60.0f;
const float TAXIWAY_HALF_WIDTH = 9.0f;
const float TAXIWAY_Z_START = -170.0f;
const float TAXIWAY_Z_END = 150.0f;
const float ENTRY_CONNECTOR_Z = -160.0f;   // taxiway -> runway (departures)
const float HOLD_SHORT_X = 38.0f;     // departures wait here if runway busy
const float EXIT_RUNWAY_Z = 70.0f;     // runway -> taxiway rapid exit start
const float EXIT_TAXIWAY_Z = 120.0f;    // rapid exit joins the taxiway here

// Passenger apron with 4 gates (stands)
const float APRON_X_MIN = 69.0f;
const float APRON_X_MAX = 162.0f;
const float APRON_Z_MIN = -100.0f;
const float APRON_Z_MAX = 100.0f;
const int   NUM_STANDS = 4;
const float STAND_X = 138.0f;    // parked aircraft centre (nose points +X)
const float STAND_Z[NUM_STANDS] = { -66.0f, -22.0f, 22.0f, 66.0f };
const float CONCOURSE_X = 168.0f;    // front face of the gate concourse

// Passenger terminal (glass hub behind the concourse) and control tower
const float TERMINAL_X = 212.0f;     // centre of the terminal
const float TERMINAL_Z = 0.0f;
const float TERMINAL_HALF_DEPTH = 22.0f;     // x from 190 to 234
const float TERMINAL_HALF_LENGTH = 60.0f;    // z from -60 to 60
const float TOWER_X = 214.0f;
const float TOWER_Z = 84.0f;

// Maintenance area with hangars (north of the apron)
const float MAINT_Z_MIN = 108.0f;
const float MAINT_Z_MAX = 205.0f;

// Perimeter fence & outer terrain
const float FENCE_MIN_X = -240.0f, FENCE_MAX_X = 260.0f;
const float FENCE_MIN_Z = -250.0f, FENCE_MAX_Z = 250.0f;
const float WORLD_HALF_SIZE = 600.0f;   // terrain extends to +/- this

// Landside "city" district outside the east fence (kept flat): hotel + offices
const float CITY_X_MIN = 265.0f, CITY_X_MAX = 450.0f;
const float CITY_Z_MIN = -140.0f, CITY_Z_MAX = 140.0f;

// Aircraft
const float AIRCRAFT_GROUND_Y = 4.0f;    // fuselage centre height when wheels touch the ground

#endif
