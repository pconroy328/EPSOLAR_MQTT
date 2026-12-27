# EPSOLAR_MQTT

Publishes EPEVER solar charge controller telemetry using libepsolar v1.6,
libmodbus, libmosquitto, cJSON and liblog4c (the existing project logger).
Build with `make` or `make CONF=Release`. Install the development headers and
libraries first. Both builds enable `-Wall -Wextra`.

    epsolar_mqtt -h localhost -p /dev/ttyUSB0 -s 60 -i 1
    epsolar_mqtt --simulate --stdout --once
    epsolar_mqtt --simulate -h localhost

The existing short options are retained; `-c` disables clock synchronization,
`-x` adds extra controller data, `-v` selects logging level 1–5, `-t` sets the
topic prefix, and `--slave` selects the Modbus address independently of `-i`.
Clock synchronization intentionally occurs every polling cycle because the
controller clock drifts rapidly. Default broker is now localhost (no discovery).

Normal data topic: `SCC/1/DATA`, JSON version 4.0. Existing names, types and
units are retained, including the legacy misspelled status key. Duplicate keys
are removed. Temperatures retain the library's Celsius units; energy is kWh.
Availability is retained on `SCC/1/STATUS` (QoS 1), with a broker Last Will.
Data is QoS 0, not retained. Simulation uses `SCC/SIM/1/DATA` and `/STATUS`.
Simulation supplies base telemetry only; `-x` is ignored in simulation.
Extra data is cached for 15 minutes; this includes extra status bits, which may
therefore be stale. Invalid base readings suppress the packet and trigger
reconnection. The v1.6 API cannot distinguish every failed read from valid data,
particularly signed values and status bits. Extra fields are not fully validated.

The service file is a generic example: create the service account, configure
serial permissions, edit the device and broker, and install the executable in
/usr/local/bin before using install.sh. Existing deployments should preserve
local settings. Logs remain in /tmp/epsolar_mqtt.log; stdout/stderr go to journal.

Run `python3 tests/test_json.py` after building Debug to check simulated JSON.
