# 9imod_ctrl

4-fin servo control for ESP32-P4-ETH, over Ethernet (TCP, port 3333).

## Layout

- `firmware/` — ESP-IDF v6.1.1 project, target `esp32p4`. See `docs/` for
  what each module (`servo_pwm`, `fin_state`, `net_eth`, `net_server`,
  `main`) does.
- `gui/fin_gui.py` — Tk control panel. **Stale**: still speaks the old
  single-fin serial protocol, not the current 4-fin TCP one.
- `docs/` — one `.md` per firmware module.

## Build and flash

```
cd firmware
idf.py set-target esp32p4
idf.py -p <COM_PORT> build flash monitor
```

## Protocol (TCP :3333)

```
ARM n       OFF n       A n <deg>      V n <dps>      T n <deg>      PING
```
`n` = fin index 0-3. Status, 10/s: `S,n,armed,target,current,pulse_us;...`

Board default: IP `192.168.1.200`, netmask `/24`, gw `192.168.1.1`.
