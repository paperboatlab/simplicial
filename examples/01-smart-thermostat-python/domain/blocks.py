"""The thermostat's heater: it samples its command each clock step and holds the power it gives the
room (a Model, domain/state.py) until the next, as a real thermostat's relay does.
"""

from domain.state import Q_HEATER


class HeaterActuator:
    """Heater actuator: receives binary ON/OFF command or continuous power ratio [0, 1]."""

    def step(self, ctx, inputs) -> dict:
        cmd = float(inputs.get("cmd", 0.0))
        return {"power": Q_HEATER * min(max(cmd, 0.0), 1.0) if cmd > 0.5 else 0.0}
