"""Laptop control window for one fin.

Install once:  pip install pyserial
Run:           python fin_gui.py
"""
import math
import queue
import threading
import time
import tkinter as tk
from tkinter import messagebox, ttk

import serial
from serial.tools import list_ports

MAX_DEG = 15


class FinGui:
    def __init__(self, root):
        self.root = root
        self.port = None
        self.lines = queue.Queue()
        self.armed = False
        self.sweeping = False
        self.sweep_start = 0.0
        self.last_status = 0.0
        self.last_sent = {}

        root.title("Fin control")
        root.resizable(False, False)
        box = ttk.Frame(root, padding=14)
        box.grid()

        row = ttk.Frame(box)
        row.grid(row=0, column=0, sticky="ew")
        ttk.Label(row, text="Port").pack(side="left")
        self.port_box = ttk.Combobox(row, width=20)
        self.port_box.pack(side="left", padx=6)
        ttk.Button(row, text="Refresh", command=self.refresh).pack(side="left")
        self.connect_btn = ttk.Button(row, text="Connect", command=self.toggle_port)
        self.connect_btn.pack(side="left", padx=6)

        self.state = tk.Label(box, text="Not connected", font=("TkDefaultFont", 12, "bold"))
        self.state.grid(row=1, column=0, pady=(12, 4))

        self.canvas = tk.Canvas(box, width=420, height=170, bg="white",
                                highlightthickness=1, highlightbackground="#bbb")
        self.canvas.grid(row=2, column=0)

        self.readout = ttk.Label(box, text="Target --    Commanded --    Pulse --")
        self.readout.grid(row=3, column=0, pady=6)

        self.angle = tk.DoubleVar(value=0)
        self.slider = tk.Scale(box, from_=-MAX_DEG, to=MAX_DEG, resolution=0.5,
                               orient="horizontal", length=420, variable=self.angle,
                               label="Fin angle (degrees)", tickinterval=5)
        self.slider.grid(row=4, column=0)
        self.slider.bind("<Button-1>", lambda _e: self.stop_sweep())

        row = ttk.Frame(box)
        row.grid(row=5, column=0, pady=6)
        for deg in (-10, -5, 0, 5, 10):
            text = "Centre" if deg == 0 else f"{deg:+d}"
            ttk.Button(row, text=text, width=7,
                       command=lambda d=deg: self.go_to(d)).pack(side="left", padx=3)
        self.sweep_btn = ttk.Button(row, text="Sweep", width=9, command=self.toggle_sweep)
        self.sweep_btn.pack(side="left", padx=3)

        row = ttk.Frame(box)
        row.grid(row=6, column=0, pady=6)
        self.speed = tk.DoubleVar(value=30)
        self.trim = tk.DoubleVar(value=0)
        ttk.Label(row, text="Speed (deg/s)").pack(side="left")
        ttk.Spinbox(row, from_=5, to=120, increment=5, width=6,
                    textvariable=self.speed).pack(side="left", padx=(4, 16))
        ttk.Label(row, text="Trim (deg)").pack(side="left")
        ttk.Spinbox(row, from_=-10, to=10, increment=0.5, width=6,
                    textvariable=self.trim).pack(side="left", padx=4)

        row = ttk.Frame(box)
        row.grid(row=7, column=0, pady=(8, 0))
        self.arm_btn = tk.Button(row, text="ARM", width=14, command=self.arm)
        self.arm_btn.pack(side="left", padx=6)
        tk.Button(row, text="OFF  (Esc)", width=18, bg="#c62828", fg="white",
                  command=self.off).pack(side="left", padx=6)

        root.bind("<Escape>", lambda _e: self.off())
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.draw_fin(0)
        self.refresh()
        self.tick()

    # ---- serial port -------------------------------------------------
    def refresh(self):
        ports = [p.device for p in list_ports.comports()]
        self.port_box["values"] = ports
        if ports and not self.port_box.get():
            self.port_box.set(ports[0])

    def toggle_port(self):
        if self.port:
            self.off()
            self.disconnect("Not connected")
            return
        try:
            port = serial.Serial()
            port.port = self.port_box.get()
            port.baudrate = 115200
            port.timeout = 0.2
            port.write_timeout = 0.5
            port.dtr = False    # avoid resetting the board
            port.rts = False
            port.open()
        except (serial.SerialException, OSError, ValueError) as err:
            messagebox.showerror("Cannot open port",
                                 f"{err}\n\nClose the VS Code serial monitor first.")
            return
        self.port = port
        self.last_status = 0.0
        self.last_sent = {}
        self.connect_btn.config(text="Disconnect")
        threading.Thread(target=self.read_loop, args=(port,), daemon=True).start()

    def disconnect(self, message):
        port, self.port = self.port, None
        self.armed = False
        self.stop_sweep()
        if port:
            try:
                port.close()
            except (serial.SerialException, OSError):
                pass
        self.connect_btn.config(text="Connect")
        self.state.config(text=message, fg="black")

    def read_loop(self, port):
        while port.is_open and port is self.port:
            try:
                line = port.readline().decode("ascii", "ignore").strip()
            except Exception:       # cable pulled out or port closed
                self.lines.put((port, None))
                return
            if line:
                self.lines.put((port, line))

    def send(self, text):
        if not self.port:
            return
        try:
            self.port.write((text + "\n").encode("ascii"))
        except (serial.SerialException, OSError):
            self.disconnect("Connection lost")

    # ---- buttons -----------------------------------------------------
    def arm(self):
        if not self.port or time.monotonic() - self.last_status > 1:
            messagebox.showinfo("Not ready", "Connect to the board first.")
            return
        self.go_to(0)
        self.send("ARM")

    def off(self):
        self.stop_sweep()
        self.angle.set(0)
        self.send("OFF")

    def go_to(self, deg):
        self.stop_sweep()
        self.angle.set(deg)

    def toggle_sweep(self):
        if self.sweeping:
            self.go_to(0)
        elif self.armed:
            self.sweeping = True
            self.sweep_start = time.monotonic()
            self.sweep_btn.config(text="Stop sweep")

    def stop_sweep(self):
        self.sweeping = False
        self.sweep_btn.config(text="Sweep")

    def close(self):
        self.off()
        self.disconnect("Not connected")
        self.root.destroy()

    # ---- runs 10 times per second ------------------------------------
    def tick(self):
        while not self.lines.empty():
            port, line = self.lines.get()
            if port is not self.port:
                continue
            if line is None:
                self.disconnect("Connection lost")
                break
            self.show_status(line)

        if self.sweeping:       # -10 to +10 degrees, 8 seconds per cycle
            t = time.monotonic() - self.sweep_start
            self.angle.set(round(20 * math.sin(2 * math.pi * t / 8)) / 2)

        if self.port:
            self.send("PING")
            self.send_changed("V", self.speed)
            self.send_changed("T", self.trim)
            if self.armed:
                self.send(f"A {self.angle.get():.1f}")
        if self.port and time.monotonic() - self.last_status > 1:
            self.armed = False
            self.state.config(text="Waiting for the board...", fg="#b26a00")
        self.root.after(100, self.tick)

    def send_changed(self, name, var):
        try:
            value = float(var.get())
        except (tk.TclError, ValueError):
            return              # user is still typing
        now = time.monotonic()
        old, when = self.last_sent.get(name, (None, 0))
        if value != old or now - when > 1:
            self.last_sent[name] = (value, now)
            self.send(f"{name} {value:.1f}")

    def show_status(self, line):
        parts = line.split(",")
        if len(parts) != 5 or parts[0] != "S":
            return
        try:
            armed, target, current, pulse = (int(parts[1]), float(parts[2]),
                                             float(parts[3]), int(parts[4]))
        except ValueError:
            return
        self.last_status = time.monotonic()
        self.armed = bool(armed)
        if not self.armed and self.sweeping:
            self.stop_sweep()
        self.state.config(text="ARMED" if armed else "Connected, servo off",
                          fg="#c62828" if armed else "#2e7d32")
        self.readout.config(text=f"Target {target:+.1f}°    "
                                 f"Commanded {current:+.1f}°    Pulse {pulse} µs")
        self.draw_fin(current)

    def draw_fin(self, deg):
        c = self.canvas
        c.delete("all")
        cx, cy, a = 170, 85, math.radians(deg)
        c.create_line(20, cy, 400, cy, dash=(4, 4), fill="#aaa")
        c.create_text(24, 14, text="water flow →", anchor="w", fill="#666")
        shape = [(-60, 0), (-45, -9), (-10, -13), (150, 0), (-10, 13), (-45, 9)]
        pts = []
        for x, y in shape:
            pts += [cx + x * math.cos(a) - y * math.sin(a),
                    cy + x * math.sin(a) + y * math.cos(a)]
        c.create_polygon(pts, fill="#263238")
        c.create_oval(cx - 5, cy - 5, cx + 5, cy + 5, fill="#ffb300", outline="")


if __name__ == "__main__":
    window = tk.Tk()
    FinGui(window)
    window.mainloop()
