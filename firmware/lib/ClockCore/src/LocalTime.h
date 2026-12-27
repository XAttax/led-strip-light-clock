#pragma once

// Central European time with the European changeover dates (last Sundays of March and October).
// The rule must be explicit: without it, the C library silently applies the US dates.
constexpr const char* kTimezone = "CET-1CEST,M3.5.0,M10.5.0/3";
