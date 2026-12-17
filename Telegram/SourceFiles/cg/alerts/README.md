# Alerts

Session evaluates watch rules using fresh Telegram observations.

## Behavior

Each round selects up to ten rules. The interval is five minutes.
Sale dates and listing status require a baseline before the first event.
The account stores the most recent 100 events and the unread count.

See the [CG overview](../README.md) for integration points.
