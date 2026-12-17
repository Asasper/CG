# Companion

Manager owns a secondary top-level Qt window and the active account view.

## Behavior

The window follows the primary window and hides on lock or tray entry.
Account changes discard widgets and stop outstanding requests.
Geometry functions are independent of Qt and accept virtual desktop coordinates.

See the [CG overview](../README.md) for integration points.
