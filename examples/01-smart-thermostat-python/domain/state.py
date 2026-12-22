"""The living room, a station object: room temperature with ambient heat loss, electric heating,
and an operable 3D window.

The engine makes one room per run and steps it after each pass of the Flow; the blocks reach it
through `room()`.
"""

import math

# Thermal constants
C_ROOM = 800.0        # J/K (thermal capacitance of the room air mass)
K_LOSS_CLOSED = 20.0  # W/K (heat transfer coefficient with window closed)
K_LOSS_OPEN = 140.0   # W/K (heat transfer coefficient when window is fully open to winter air)
Q_HEATER = 1500.0     # W (baseboard convection heater maximum power)
T_AMB_BASE = 2.0      # °C (winter baseline outdoor temperature)
T_AMB_AMP = 6.0       # °C (sinusoidal diurnal amplitude)
T_AMB_FREQ = 0.05     # Hz (weather fluctuation frequency)


class RoomThermostat:
    """The room, a Model (simplicial#108): its state [t_room, window_opening] is what the run's solver
    integrates from derivatives(), with the heater's power held between the thermostat's samples."""

    def __init__(self, open_window: bool = False) -> None:
        self.t_room = 18.5         # °C (initial indoor room temperature)
        self.t_amb = T_AMB_BASE    # °C (current outdoor ambient temperature)
        self.heater_on = 0.0       # 1.0 = ON, 0.0 = OFF (for the scene)
        self.window_open = bool(open_window)  # the `open_window` variable, bound in the descriptor
        self.window_opening = 0.0  # 0.0 (shut) to 1.0 (fully open), smoothly animated
        self.sim_time = 0.0

    def initial(self) -> list[float]:
        return [self.t_room, self.window_opening]

    def derivatives(self, t, x, inputs) -> list[float]:
        t_room, opening = x
        self.sim_time = t  # what read() and the scene show is from the last evaluation, not the major step
        # Ambient diurnal outdoor temperature
        self.t_amb = T_AMB_BASE + T_AMB_AMP * math.sin(2.0 * math.pi * T_AMB_FREQ * t)
        power = float(inputs.get("power", 0.0))
        self.heater_on = 1.0 if power > 0.0 else 0.0
        # The window swings at 2/s towards open or shut (~0.6 s), easing over its last 5 %.
        target = 1.0 if self.window_open else 0.0
        d_opening = min(2.0, max(-2.0, (target - opening) / 0.05))
        # Thermal energy balance: C_room * dT_room/dt = Q_in - Q_loss
        k_eff = K_LOSS_CLOSED + (K_LOSS_OPEN - K_LOSS_CLOSED) * opening
        d_room = (power - k_eff * (t_room - self.t_amb)) / C_ROOM
        return [d_room, d_opening]

    def read(self, x) -> dict:
        """The linked block's outputs, and what the Console shows when a run is done."""
        self.t_room, self.window_opening = x
        return {"t_room": self.t_room, "t_amb": self.t_amb}

    def entities(self, id: str, z: float, x=None) -> list[dict]:
        """Architectural cross-section of a living room with baseboard heater, digital thermostat, and 3D window."""
        if x is not None:
            self.t_room, self.window_opening = x
        return [{**e, "id": f"{id}/{e['id']}"} for e in [
            # Room floor (dark charcoal wood parquet)
            {"id": "floor", "shape": "box", "pos": [0, -1.5, 0], "size": [6.0, 0.2, 4.0], "color": "#2a2d32"},
            # Solid interior left wall behind the baseboard radiator
            {"id": "left_wall", "shape": "box", "pos": [-2.95, 0.4, 0], "size": [0.1, 3.8, 4.0], "color": "#1e2124"},
            # Back wall structural panels framing the scenic window and thermostat
            {"id": "back_wall_top", "shape": "box", "pos": [-1.2, 1.85, -1.95], "size": [1.8, 0.9, 0.1], "color": "#1e2124"},
            {"id": "back_wall_bottom", "shape": "box", "pos": [-1.2, -1.05, -1.95], "size": [1.8, 0.7, 0.1], "color": "#1e2124"},
            {"id": "back_wall_left", "shape": "box", "pos": [-2.55, 0.4, -1.95], "size": [0.9, 3.8, 0.1], "color": "#1e2124"},
            {"id": "back_wall_right", "shape": "box", "pos": [1.35, 0.4, -1.95], "size": [3.3, 3.8, 0.1], "color": "#1e2124"},
            # Window outer frame & sill (centered at x=-1.2 on back wall)
            {"id": "window_sill", "shape": "box", "pos": [-1.2, -0.65, -1.90], "size": [1.8, 0.08, 0.22], "color": "#334155"},
            {"id": "window_lintel", "shape": "box", "pos": [-1.2, 1.45, -1.90], "size": [1.8, 0.08, 0.22], "color": "#334155"},
            {"id": "window_jamb_left", "shape": "box", "pos": [-2.05, 0.4, -1.90], "size": [0.08, 2.02, 0.22], "color": "#334155"},
            {"id": "window_jamb_right", "shape": "box", "pos": [-0.35, 0.4, -1.90], "size": [0.08, 2.02, 0.22], "color": "#334155"},
            # Deep winter dusk exterior backdrop outside the window
            {"id": "window_backdrop", "shape": "box", "pos": [-1.2, 0.4, -2.15], "size": [2.0, 2.2, 0.05], "color": "#0b132b"},
            # Baseboard convection heater housing (on left wall)
            {"id": "heater_unit", "shape": "box", "pos": [-2.4, -1.3, 0], "size": [0.4, 0.3, 2.4], "color": "#3f464d"},
            # Thermostat wall plate (on right side of back wall)
            {"id": "thermostat_plate", "shape": "box", "pos": [1.2, 0.3, -1.88], "size": [0.6, 0.6, 0.06], "color": "#16181a"},
            *self.patch(),
        ]]

    def patch(self) -> list[dict]:
        """Dynamic per-frame state visualizations (heater glow, heat plumes, dial color, animated 3D window)."""
        heater_active = self.heater_on > 0.5
        heat_color = "#f97316" if heater_active else "#3f464d"
        plume_scale = 1.0 if heater_active else 0.05
        dial_color = "#38bdf8" if self.t_room < 20.5 else ("#22c55e" if self.t_room <= 22.0 else "#f97316")

        # 3D Window sash opening kinematics (hinged at left jamb x=-2.0, z=-1.90)
        theta = 1.25 * self.window_opening
        xh, zh = -2.0, -1.90
        radius = 0.80
        wx = xh + radius * math.cos(theta)
        wz = zh + radius * math.sin(theta)

        # Freezing cold draft gust entering through window (pulsing wind)
        gust_pulse = 0.85 + 0.15 * math.sin(8.0 * self.sim_time)
        draft_scale = max(0.001, self.window_opening * gust_pulse)
        draft_pos_z = -1.90 + 0.6 * self.window_opening

        return [
            # Baseboard heater active glow element
            {"id": "heater_glow", "shape": "box", "pos": [-2.4, -1.2, 0], "size": [0.38, 0.1, 2.2], "color": heat_color},
            # Rising convective heat plume
            {"id": "heat_plume", "shape": "box", "pos": [-2.4, -0.6 * plume_scale, 0], "size": [0.3, 1.0 * plume_scale, 2.0], "color": heat_color},
            # Digital thermostat dial face
            {"id": "thermostat_dial", "shape": "box", "pos": [1.2, 0.3, -1.82], "size": [0.4, 0.4, 0.08], "color": dial_color},
            # Operable 3D window sash & glass pane
            {"id": "window_sash", "shape": "box", "pos": [round(wx, 4), 0.4, round(wz, 4)], "size": [1.62, 1.92, 0.06], "rot": [0.0, -round(theta, 4), 0.0], "color": "#475569"},
            {"id": "window_glass", "shape": "box", "pos": [round(wx, 4), 0.4, round(wz, 4)], "size": [1.50, 1.80, 0.04], "rot": [0.0, -round(theta, 4), 0.0], "color": "#38bdf8"},
            # Inflowing freezing outdoor breeze draft
            {"id": "cold_draft", "shape": "box", "pos": [-1.2, 0.4, round(draft_pos_z, 3)], "size": [1.2, 0.9, 1.1], "scale": [round(draft_scale, 3), round(draft_scale, 3), round(draft_scale, 3)], "color": "#a5f3fc"},
        ]
