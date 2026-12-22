"""01-smart-thermostat-python: Home Thermal Comfort & Bang-Bang Hysteresis.

The station file Simplicial's engine loads into a Python runtime (paperboat_runtime): it registers
the room (a Model: its physics as derivatives the run's solver integrates, and its 3D scene) and the
heater the Flow wires to it.
"""

import paperboat_runtime as pb

from domain.blocks import HeaterActuator
from domain.state import RoomThermostat

pb.register("room", RoomThermostat, definition={
    "base": "model",
    "label": "Living Room",
    "description": "Room air, walls, window and a baseboard heater",
    "props": {"open_window": False},
    "block": {"inputs": ["power"], "outputs": ["t_room", "t_amb"]},
})
pb.register("heater", HeaterActuator, definition={
    "label": "Heater · Baseboard Radiator",
    "inputs": ["cmd"],
    "outputs": ["power"],
})
