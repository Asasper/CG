# Model

Money, freshness, deduplication and alert transitions are pure C++ functions.

## Behavior

Amounts use integer minor units. Conversion requires a positive finite rate.
Future timestamps expire. At five minutes a quote becomes stale.
Only fresh observations can change alert state.

See the [CG overview](../README.md) for integration points.
