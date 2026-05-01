# hooks/

Claude Code hook scripts that POST Hook events to the Bridge.

The hook surface is the next PR — for now this directory is a marker. While
the firmware/bridge are still in flux, develop and test hook scripts against
`tools/fake_device.py` (different port, same HTTP API). Point hooks at the
real Bridge once it is running.
