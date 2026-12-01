"""Interfaz USB CDC para la estación STM32F411."""
import tkinter as tk
from tkinter import ttk
from collections import deque
from time import monotonic

import numpy as np
import serial
from serial.tools import list_ports
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg
from matplotlib.figure import Figure


def spectrum(raw, fs):
    volts = np.asarray(raw, dtype=float) * (3.3 / 4095)
    window = np.hanning(len(volts))
    magnitudes = np.abs(np.fft.rfft((volts - volts.mean()) * window)) / window.sum()
    magnitudes[1:-1] *= 2
    return volts, np.fft.rfftfreq(len(volts), 1 / fs), magnitudes


class Station:
    def __init__(self, root):
        self.root = root
        root.title("Estación STM32 · Adquisición y control")
        root.geometry("1160x820")
        root.minsize(950, 720)
        self.link = None
        self.rx = bytearray()
        self.block = None
        self.trace = deque(maxlen=300)
        self.start = monotonic()
        self.dirty = False
        self.last_plot = 0
        self.bits = {}
        self.readback = {}
        self.out_state = {}
        self.measure = tk.StringVar(value="ADC sin muestras")
        self.fft_status = tk.StringVar(value="FFT sin captura")
        self.state = tk.StringVar(value="Desconectado")
        self.scan = tk.StringVar(value="Escaneo pendiente")
        self.init_ui()
        self.refresh()
        root.protocol("WM_DELETE_WINDOW", self.close)
        root.after(20, self.poll)

    def init_ui(self):
        top = ttk.Frame(self.root, padding=8)
        top.pack(fill="x")
        self.port = ttk.Combobox(top, width=12, state="readonly")
        self.port.pack(side="left")
        ttk.Button(top, text="Actualizar COM", command=self.refresh).pack(side="left", padx=4)
        ttk.Button(top, text="Conectar", command=self.connect).pack(side="left")
        ttk.Button(top, text="Desconectar", command=self.disconnect).pack(side="left", padx=4)
        ttk.Label(top, textvariable=self.state).pack(side="left", padx=8)

        body = ttk.Frame(self.root, padding=(8, 0, 8, 8))
        body.pack(fill="both", expand=True)
        left = ttk.Frame(body)
        left.pack(side="left", fill="y", padx=(0, 8))
        right = ttk.Frame(body)
        right.pack(side="left", fill="both", expand=True)

        i2c = ttk.LabelFrame(left, text="Expansor I²C", padding=6)
        i2c.pack(fill="x")
        ttk.Button(i2c, text="Escanear bus", command=lambda: self.send("I2C SCAN")).pack(anchor="w")
        ttk.Label(i2c, textvariable=self.scan, wraplength=310).pack(anchor="w")
        self.variant = ttk.Combobox(i2c, width=15, values=("PCF8574", "PCF8574A"), state="readonly")
        self.variant.current(0)
        self.variant.pack(anchor="w")
        self.pcf_panel = ttk.Frame(i2c)
        self.pcf_panel.pack(fill="x")
        self.variant.bind("<<ComboboxSelected>>", lambda _: self.build_pcf())
        self.build_pcf()

        outputs = ttk.LabelFrame(left, text="Salidas digitales", padding=6)
        outputs.pack(fill="x", pady=4)
        for i, pin in enumerate(("PC13", "PB12"), 1):
            row = ttk.Frame(outputs)
            row.pack(anchor="w", pady=2)
            self.out_state[i] = tk.StringVar(value=f"{pin} · —")
            ttk.Label(row, textvariable=self.out_state[i], width=16).pack(side="left")
            for label, op in (("ON", "ON"), ("OFF", "OFF"), ("Alternar", "TOGGLE")):
                ttk.Button(row, text=label, width=7, command=lambda i=i, op=op: self.send(f"OUT {i} {op}")).pack(side="left")

        pwm = ttk.LabelFrame(left, text="PWM · PA1", padding=6)
        pwm.pack(fill="x", pady=4)
        self.hz = self.field(pwm, "Frecuencia [Hz]", "50")
        self.duty = self.field(pwm, "Ciclo [%]", "50")
        ttk.Button(pwm, text="Aplicar PWM", command=self.set_pwm).pack(anchor="w")

        adc = ttk.LabelFrame(left, text="ADC · PA0", padding=6)
        adc.pack(fill="x")
        ttk.Label(adc, textvariable=self.measure).pack(anchor="w")
        ttk.Button(adc, text="Leer ADC", command=lambda: self.send("ADC RD 0")).pack(anchor="w")
        self.interval = self.field(adc, "Envío a gráfica [ms]", "50")
        rates = ("250", "500", "1000", "2000", "4000")
        self.stream_rate = self.field(adc, "ADC continuo [Hz]", "1000", rates)
        line = ttk.Frame(adc)
        line.pack(fill="x")
        ttk.Button(line, text="Iniciar gráfica", command=self.start_stream).pack(side="left")
        ttk.Button(line, text="Detener", command=lambda: self.send("ADC STOP")).pack(side="left")
        self.fs = self.field(adc, "FFT · muestreo [Hz]", "1000", rates)
        self.size = self.field(adc, "FFT · muestras", "512", ("256", "512", "1024"))
        ttk.Button(adc, text="Capturar FFT", command=self.start_block).pack(anchor="w")

        ttk.Label(right, textvariable=self.fft_status, wraplength=690).pack(anchor="w")
        fig = Figure(figsize=(6, 4), dpi=92, layout="constrained")
        self.time_ax, self.fft_ax = fig.subplots(2, 1)
        self.time_ax.set(xlabel="Tiempo [s]", ylabel="ADC [V]", ylim=(-0.1, 3.4))
        self.fft_ax.set(xlabel="Frecuencia [Hz]", ylabel="Magnitud [V pico]")
        for axis in (self.time_ax, self.fft_ax):
            axis.grid(alpha=0.25)
        (self.time_line,) = self.time_ax.plot([], [], color="#06796f")
        (self.fft_line,) = self.fft_ax.plot([], [], color="#2754a1")
        self.canvas = FigureCanvasTkAgg(fig, master=right)
        self.canvas.get_tk_widget().pack(fill="both", expand=True)

        log_box = ttk.LabelFrame(right, text="Registro USB", padding=4)
        log_box.pack(fill="x")
        self.log = tk.Text(log_box, height=7, wrap="word", state="disabled", font=("Consolas", 9))
        self.log.pack(fill="x")
        row = ttk.Frame(log_box)
        row.pack(fill="x")
        self.manual = ttk.Entry(row)
        self.manual.pack(side="left", fill="x", expand=True)
        self.manual.bind("<Return>", lambda _: self.send(self.manual.get()))
        ttk.Button(row, text="Enviar", command=lambda: self.send(self.manual.get())).pack(side="left")

    @staticmethod
    def field(parent, name, value, choices=None):
        row = ttk.Frame(parent)
        row.pack(fill="x", pady=2)
        ttk.Label(row, text=name, width=21).pack(side="left")
        if choices:
            field = ttk.Combobox(row, width=9, values=choices, state="readonly")
            field.set(value)
        else:
            field = ttk.Entry(row, width=11)
            field.insert(0, value)
        field.pack(side="left")
        return field

    def build_pcf(self):
        for child in self.pcf_panel.winfo_children():
            child.destroy()
        self.bits.clear()
        self.readback.clear()
        base = 0x38 if self.variant.get() == "PCF8574A" else 0x20
        for addr in (base, base + 1):
            panel = ttk.LabelFrame(self.pcf_panel, text=f"0x{addr:02X}", padding=3)
            panel.pack(fill="x")
            row = ttk.Frame(panel)
            row.pack()
            self.bits[addr] = [tk.IntVar(value=1) for _ in range(8)]
            for i, bit in enumerate(self.bits[addr]):
                ttk.Checkbutton(row, text=str(i), variable=bit, width=2).pack(side="left")
            row = ttk.Frame(panel)
            row.pack(anchor="w")
            ttk.Button(row, text="Escribir", width=8, command=lambda a=addr: self.write_pcf(a)).pack(side="left")
            ttk.Button(row, text="Leer", width=6, command=lambda a=addr: self.send(f"PCF RD 0x{a:02X}")).pack(side="left")
            self.readback[addr] = tk.StringVar(value="Sin verificar")
            ttk.Label(panel, textvariable=self.readback[addr]).pack(anchor="w")

    def write_pcf(self, addr):
        value = sum(bit.get() << i for i, bit in enumerate(self.bits[addr]))
        self.send(f"PCF WR 0x{addr:02X} 0x{value:02X}")

    def refresh(self):
        old = self.port.get()
        ports = [p.device for p in list_ports.comports()]
        self.port["values"] = ports
        self.port.set(old if old in ports else ports[0] if ports else "")

    def connect(self):
        if self.link or not self.port.get():
            return
        try:
            self.link = serial.Serial(self.port.get(), 115200, timeout=0, write_timeout=0.15)
            self.link.reset_input_buffer()
            self.rx.clear()
            self.state.set(f"Abierto · {self.link.port} · verificando")
            self.send("ADC STOP")
            self.send("PING")
            self.send("OUT 1 RD")
            self.send("OUT 2 RD")
        except (serial.SerialException, OSError) as error:
            self.disconnect()
            self.record(str(error))

    def disconnect(self):
        if self.link:
            try:
                self.link.close()
            except (serial.SerialException, OSError):
                pass
        self.link = None
        self.block = None
        self.state.set("Desconectado")
        self.scan.set("Escaneo pendiente")
        for state in self.readback.values():
            state.set("Sin verificar")
        for i, pin in enumerate(("PC13", "PB12"), 1):
            self.out_state[i].set(f"{pin} · —")

    def close(self):
        self.disconnect()
        self.root.destroy()

    def record(self, line):
        self.log.configure(state="normal")
        self.log.insert("end", line + "\n")
        lines = int(self.log.index("end-1c").split(".")[0])
        if lines > 400:
            self.log.delete("1.0", f"{lines - 400}.0")
        self.log.see("end")
        self.log.configure(state="disabled")

    def send(self, command):
        if not self.link:
            self.record("Selecciona un COM y conecta la estación.")
            return
        try:
            packet = command.strip().encode("ascii")
            if not packet or len(packet) > 79 or b"\n" in packet or b"\r" in packet:
                self.record("Ingresa un comando ASCII de 1 a 79 caracteres.")
                return
            if self.link.write(packet + b"\n") != len(packet) + 1:
                raise serial.SerialTimeoutException("Envío serial incompleto")
            self.record("> " + command)
        except UnicodeEncodeError:
            self.record("El comando debe usar caracteres ASCII.")
        except (serial.SerialException, OSError) as error:
            self.record(str(error))
            self.disconnect()

    def get_int(self, field, lo, hi):
        try:
            value = int(field.get())
            if lo <= value <= hi:
                return value
        except ValueError:
            pass
        self.record(f"El valor debe ser un entero entre {lo} y {hi}.")
        return None

    def set_pwm(self):
        hz = self.get_int(self.hz, 10, 20000)
        duty = self.get_int(self.duty, 0, 100)
        if hz is not None and duty is not None:
            self.send(f"PWM 1 FREQ {hz} DUTY {duty}")

    def start_stream(self):
        interval = self.get_int(self.interval, 20, 5000)
        if interval is not None:
            self.send(f"ADC STREAM 0 {interval} {self.stream_rate.get()}")

    def start_block(self):
        self.send(f"ADC BLOCK 0 {self.size.get()} {self.fs.get()}")

    def poll(self):
        if self.link:
            try:
                self.rx.extend(self.link.read(4096))
                while b"\n" in self.rx:
                    index = self.rx.index(10)
                    line = self.rx[:index].decode("ascii", errors="replace").strip()
                    del self.rx[:index + 1]
                    try:
                        self.handle(line)
                    except (ValueError, IndexError, KeyError):
                        self.block = None
                        self.record("Respuesta inesperada · " + line)
                if len(self.rx) > 4096:
                    self.rx.clear()
                    self.record("Trama sin fin de línea.")
            except (serial.SerialException, OSError) as error:
                self.disconnect()
                self.record(str(error))
        if self.dirty and monotonic() - self.last_plot >= 0.12:
            self.plot_trace()
        self.root.after(20, self.poll)

    def handle(self, line):
        tokens = line.split()
        if not tokens:
            return
        key = tokens[0]
        if key != "S":
            self.record("< " + line)
        if line == "OK PONG":
            self.state.set(f"Conectado · {self.link.port}")
        elif tokens[:2] == ["OK", "I2C"]:
            seen = set(tokens[2:])
            self.scan.set("Detectados · " + " ".join(tokens[2:]) if seen != {"NONE"} else "Ningún dispositivo detectado")
            for addr, label in self.readback.items():
                label.set("Presente · lectura pendiente" if f"0x{addr:02X}" in seen else "Ausente")
        elif tokens[:2] in (["OK", "PCF"], ["OK", "WR"]):
            addr, value = (int(item, 16) for item in tokens[2:4])
            action = "Leído" if tokens[1] == "PCF" else "Escrito"
            if addr in self.readback:
                self.readback[addr].set(f"{action} · 0x{value:02X} · P7…P0 {value:08b}")
        elif tokens[:2] == ["ERR", "PCF"]:
            addr = int(tokens[2], 16)
            if addr in self.readback:
                self.readback[addr].set("Sin respuesta")
        elif tokens[:2] == ["OK", "OUT"]:
            i, state = map(int, tokens[2:])
            pin = "PC13" if i == 1 else "PB12"
            self.out_state[i].set(f"{pin} · {'ON' if state else 'OFF'}")
        elif tokens[:2] == ["OK", "STREAM"]:
            self.trace.clear()
            self.start = monotonic()
            if len(tokens) == 4:
                self.time_ax.set_title(f"ADC continuo · {int(tokens[3])} Hz · envío cada {int(tokens[2])} ms")
                self.canvas.draw_idle()
        elif tokens[:2] == ["OK", "ADC"] or key == "ADC":
            raw, volts = (int(tokens[-2]), float(tokens[-1]))
            self.measure.set(f"ADC · {raw} cuentas · {volts:.3f} V")
            if key == "ADC":
                self.trace.append((monotonic() - self.start, volts))
                self.dirty = True
        elif line == "OK BLOCK":
            self.block = None
            self.dirty = False
            self.fft_status.set("Capturando bloque…")
        elif line == "OK STOP":
            self.block = None
            if self.fft_status.get() == "Capturando bloque…":
                self.fft_status.set("Captura detenida")
        elif key == "DATA":
            n, fs, ms = map(int, tokens[1:])
            if n not in (256, 512, 1024) or fs <= 0 or ms <= 0:
                raise ValueError("Cabecera FFT inválida")
            self.block = (n, fs, ms, [])
        elif key == "S" and self.block:
            n, _, _, raw = self.block
            values = list(map(int, tokens[2:]))
            if int(tokens[1]) != len(raw) or len(raw) + len(values) > n or any(not 0 <= x <= 4095 for x in values):
                self.block = None
                self.fft_status.set("Bloque FFT incompleto")
                return
            raw.extend(values)
        elif key == "END":
            self.finish_fft()
        elif line == "ERR ADC_FALLO":
            self.block = None
            self.fft_status.set("Fallo ADC · revisa la configuración y reinicia")

    def plot_trace(self):
        if self.trace:
            t, v = zip(*self.trace)
            self.time_line.set_data(t, v)
            self.time_ax.set_xlim(max(0, t[0] - 0.05), max(t[0] + 0.2, t[-1] + 0.05))
            self.canvas.draw_idle()
        self.last_plot = monotonic()
        self.dirty = False

    def finish_fft(self):
        block, self.block = self.block, None
        if not block or len(block[3]) != block[0]:
            self.fft_status.set("Bloque FFT incompleto")
            return
        n, fs, ms, raw = block
        measured = (n - 1) * 1000 / ms
        v, f, mag = spectrum(raw, fs)
        self.time_ax.set_title("")
        self.time_line.set_data(np.arange(n) / fs, v)
        self.time_ax.set_xlim(0, n / fs)
        self.fft_line.set_data(f, mag)
        self.fft_ax.set(xlim=(0, fs / 2), ylim=(0, max(0.01, float(mag.max()) * 1.12)))
        peak = int(np.argmax(mag[1:])) + 1
        result = f"Pico {f[peak]:.2f} Hz · {mag[peak]:.3f} V pico" if np.ptp(raw) >= 4 else "Sin componente alterna apreciable"
        timing = " · revisar temporización" if abs(measured / fs - 1) > 0.02 else ""
        self.fft_status.set(f"{result} | Δf {fs/n:.2f} Hz | Nyquist {fs/2:g} Hz | fs {fs:g} Hz (verificada ≈ {measured:.1f} Hz){timing}")
        self.canvas.draw_idle()


if __name__ == "__main__":
    root = tk.Tk()
    Station(root)
    root.mainloop()
