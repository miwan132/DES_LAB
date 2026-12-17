#!/usr/bin/env python3
"""Panel sterowania rejestratorem BMP280 + SD po UART.

Wymaga: pip install pyserial
"""
import re
import time
import tkinter as tk
from collections import deque
from tkinter import messagebox, scrolledtext, ttk

import serial
from serial.tools import list_ports

SEND_GAP_MS = 250  # firmware gubi znaki, gdy poprzednia komenda jeszcze czeka
BOOT_DELAY_MS = 2000  # otwarcie portu może zresetować płytkę (DTR)
MEASUREMENT = re.compile(r"BMP280 T=(-?\d+\.\d+) C, P=(\d+) Pa")


class App:
    def __init__(self, root):
        self.root = root
        self.ser = None
        self.rx = b""
        self.queue = deque()
        self.last_send = 0.0

        root.title("Rejestrator BMP280")
        root.minsize(560, 500)

        self.port = tk.StringVar()
        self.baud = tk.StringVar(value="9600")
        self.rate = tk.StringVar(value="1")
        self.temp = tk.StringVar(value="--.-- °C")
        self.press = tk.StringVar(value="---- hPa")
        self.bmp = tk.StringVar(value="BMP280: ?")
        self.sd = tk.StringVar(value="Karta SD: ?")
        self.custom = tk.StringVar()
        self.buttons = []

        self.build_ui()
        self.refresh_ports()
        self.set_connected(False)
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.poll()

    # --- interfejs ---------------------------------------------------------
    def build_ui(self):
        main = ttk.Frame(self.root, padding=10)
        main.pack(fill="both", expand=True)

        top = ttk.Frame(main)
        top.pack(fill="x")
        ttk.Label(top, text="Port").pack(side="left")
        self.port_box = ttk.Combobox(top, textvariable=self.port, width=18,
                                     postcommand=self.refresh_ports)
        self.port_box.pack(side="left", padx=5)
        ttk.Label(top, text="Baud").pack(side="left")
        ttk.Combobox(top, textvariable=self.baud, width=8,
                     values=("9600", "19200", "38400", "57600", "115200")
                     ).pack(side="left", padx=5)
        self.connect_btn = ttk.Button(top, text="Połącz", command=self.toggle)
        self.connect_btn.pack(side="left")

        values = ttk.Frame(main, padding=(0, 12))
        values.pack(fill="x")
        for var in (self.temp, self.press):
            ttk.Label(values, textvariable=var, font=("TkDefaultFont", 26),
                      anchor="center").pack(side="left", expand=True)

        status = ttk.Frame(main)
        status.pack(fill="x")
        for var in (self.bmp, self.sd):
            ttk.Label(status, textvariable=var).pack(side="left", expand=True)

        self.button_group(main, "Pomiary", [
            ("Odczytaj teraz", "READ"), ("Zapisz na SD", "SD_SAVE"),
            ("Status", "STATUS"), ("Ping", "PING")])
        sd_box = self.button_group(main, "Karta SD", [
            ("Sprawdź", "SD_STATUS"), ("Zamontuj", "SD_INIT"),
            ("Odmontuj", "SD_UNMOUNT")])
        clear = ttk.Button(sd_box, text="Wyczyść plik", command=self.clear_file)
        clear.pack(side="left", padx=3)
        self.buttons.append(clear)

        rate = ttk.Frame(main, padding=(0, 6))
        rate.pack(fill="x")
        ttk.Label(rate, text="Odczyt co (s)").pack(side="left")
        ttk.Spinbox(rate, from_=1, to=32767, textvariable=self.rate,
                    width=7).pack(side="left", padx=5)
        set_btn = ttk.Button(rate, text="Ustaw", command=self.set_rate)
        set_btn.pack(side="left")
        self.buttons.append(set_btn)

        self.log = scrolledtext.ScrolledText(main, height=12, state="disabled")
        self.log.pack(fill="both", expand=True, pady=6)

        bottom = ttk.Frame(main)
        bottom.pack(fill="x")
        entry = ttk.Entry(bottom, textvariable=self.custom)
        entry.pack(side="left", fill="x", expand=True)
        entry.bind("<Return>", lambda _e: self.send_custom())
        send_btn = ttk.Button(bottom, text="Wyślij", command=self.send_custom)
        send_btn.pack(side="left", padx=(5, 0))
        self.buttons.append(send_btn)

    def button_group(self, parent, title, items):
        box = ttk.LabelFrame(parent, text=title, padding=6)
        box.pack(fill="x", pady=(8, 0))
        for label, cmd in items:
            b = ttk.Button(box, text=label, command=lambda c=cmd: self.send(c))
            b.pack(side="left", padx=3)
            self.buttons.append(b)
        return box

    # --- połączenie --------------------------------------------------------
    def refresh_ports(self):
        ports = [p.device for p in list_ports.comports()]
        self.port_box["values"] = ports
        if ports and not self.port.get():
            self.port.set(ports[0])

    def set_connected(self, on):
        self.connect_btn["text"] = "Rozłącz" if on else "Połącz"
        for b in self.buttons:
            b.state(["!disabled"] if on else ["disabled"])

    def toggle(self):
        if self.ser:
            self.disconnect()
            return
        try:
            self.ser = serial.Serial(self.port.get(), int(self.baud.get()),
                                     timeout=0, write_timeout=1)
        except (serial.SerialException, ValueError) as err:
            messagebox.showerror("Nie można otworzyć portu", str(err))
            return
        self.rx = b""
        self.last_send = time.monotonic() + BOOT_DELAY_MS / 1000
        self.queue.append("STATUS")
        self.set_connected(True)
        self.write_log(f"Połączono z {self.port.get()}")

    def disconnect(self):
        if self.ser:
            self.ser.close()
            self.ser = None
        self.queue.clear()
        self.bmp.set("BMP280: ?")
        self.sd.set("Karta SD: ?")
        self.set_connected(False)
        self.write_log("Rozłączono")

    def close(self):
        if self.ser:
            self.ser.close()
        self.root.destroy()

    # --- komendy -----------------------------------------------------------
    def send(self, cmd):
        if self.ser:
            self.queue.append(cmd)

    def send_custom(self):
        cmd = self.custom.get().strip()
        if not cmd:
            return
        if len(cmd) > 31 or not cmd.isascii():
            messagebox.showwarning("Komenda", "Maksymalnie 31 znaków ASCII.")
            return
        self.send(cmd)
        self.custom.set("")

    def set_rate(self):
        try:
            seconds = int(self.rate.get())
        except ValueError:
            seconds = 0
        # RATE=0 zalałoby UART ciągłymi odczytami
        if not 1 <= seconds <= 32767:
            messagebox.showwarning("Interwał", "Podaj liczbę od 1 do 32767.")
            return
        self.send(f"RATE={seconds}")

    def clear_file(self):
        if messagebox.askyesno("Wyczyść plik",
                               "Usunąć wszystkie pomiary z DANE.CSV?"):
            self.send("SD_CLEAR")

    # --- pętla I/O ---------------------------------------------------------
    def poll(self):
        if self.ser:
            try:
                now = time.monotonic()
                if self.queue and now - self.last_send >= SEND_GAP_MS / 1000:
                    cmd = self.queue.popleft()
                    self.ser.write((cmd + "\n").encode("ascii"))
                    self.last_send = now
                    self.write_log(f"> {cmd}")
                self.rx += self.ser.read(self.ser.in_waiting or 1)
                *lines, self.rx = self.rx.split(b"\n")
                for raw in lines:
                    self.handle(raw.decode("utf-8", "replace").strip())
            except (serial.SerialException, OSError) as err:
                self.write_log(f"Błąd portu: {err}")
                self.disconnect()
        self.root.after(50, self.poll)

    def handle(self, line):
        if not line:
            return
        self.write_log(line)
        match = MEASUREMENT.search(line)
        if match:
            self.temp.set(f"{match[1]} °C")
            self.press.set(f"{int(match[2]) / 100:.2f} hPa")
            self.bmp.set("BMP280: OK")
        elif line.endswith("BMP280 OK"):
            self.bmp.set("BMP280: OK")
        elif "BMP280" in line and ("FAIL" in line or "error" in line):
            self.bmp.set("BMP280: błąd")
        elif line.endswith("SD OK"):
            self.sd.set("Karta SD: OK")
        elif line.endswith(("SD FAIL", "SD_FAIL", "CLEAR FAILED")):
            self.sd.set("Karta SD: błąd")
        elif line.endswith("Karta odmontowana"):
            self.sd.set("Karta SD: odmontowana")

    def write_log(self, text):
        self.log["state"] = "normal"
        self.log.insert("end", f"{time.strftime('%H:%M:%S')}  {text}\n")
        # ogranicz log, żeby długa sesja nie zjadała pamięci
        if int(self.log.index("end-1c").split(".")[0]) > 1000:
            self.log.delete("1.0", "200.0")
        self.log.see("end")
        self.log["state"] = "disabled"


if __name__ == "__main__":
    window = tk.Tk()
    App(window)
    window.mainloop()
