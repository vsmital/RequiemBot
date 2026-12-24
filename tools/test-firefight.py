"""Synthetic telemetry tests, separate from the human playtest."""
import contextlib
import io
from pathlib import Path
import runpy
import unittest

replay = runpy.run_path(str(Path(__file__).with_name("check-firefight.py")))["replay"]


def sample(ms, event, x, bot=100, host=100, shots=0, los=1, action="strafe"):
    return (f"combat={event} ms={ms} botHp={bot} hostHp={host} hostDead=0 los={los} "
            f"mask=32 action={action} yaw=0 ammo={100-shots} shots={shots} armor=0 "
            f"pos={x},0,0 host={x},0,30")


class Firefight(unittest.TestCase):
    def setUp(self):
        self.rows = [
            sample(100, "engage", 0),
            sample(250, "hurt", 3, 92, action="evade"),
            sample(400, "shot", 6, 92, 92, 1),
            sample(500, "resume", 7, 92, 92, 1, 0),
            sample(700, "pursue", 10, 92, 92, 1, 0),
        ]

    def test_exchange(self):
        with contextlib.redirect_stdout(io.StringIO()):
            replay(self.rows)

    def test_private_effects(self):
        rows = ["hurt muted=1", "strafe tilt off offset=636", "strafe tilt off offset=2476",
                "host strafe ms=250 roll=0", "host strafe ms=300 roll=-0.1",
                "strafe tilt restored offset=636", "hurt restored=1"]
        with contextlib.redirect_stdout(io.StringIO()) as output:
            replay(self.rows+rows)
            for broken in (rows[:-1], rows[:1]+rows[2:], ["hurt muted=0"]):
                with self.assertRaises(SystemExit):
                    replay(self.rows+broken)
        self.assertIn("samples 2, nonzero roll 1", output.getvalue())
        self.assertIn("0x27c restored on live object=True", output.getvalue())

    def test_command_changes(self):
        commands = [f"command={mask} input ms={ms}" for mask, ms in
                    [(16,100), (1,165), (16,315), (0,330), (1,340)]]
        with contextlib.redirect_stdout(io.StringIO()) as output:
            replay(commands+self.rows)
        self.assertIn("changes 2, within 150 ms of previous command 1", output.getvalue())

    def test_diagonal_and_cues(self):
        rows = [s.replace("mask=32", "mask=33") for s in self.rows]
        rows = ["pose=host ms=300 cue=0", "weaponCue=8 ms=400 delay=350"] + rows + ["pose=host ms=450 cue=1"]
        with contextlib.redirect_stdout(io.StringIO()) as output:
            replay(rows)
        self.assertIn("forward including diagonal 300 ms", output.getvalue())
        self.assertIn("160 ms of 1/1", output.getvalue())
        with self.assertRaises(SystemExit):
            replay(rows+["weaponCue=8 ms=700 delay=350"])

    def test_reject(self):
        for rows in [
            self.rows[:1]+self.rows[2:],
            self.rows+["combat=retry"],
            self.rows+[sample(5000, "pursue", 12, los=0)],
            self.rows+[sample(900, "shot", 14, shots=2, los=0)],
            [row.replace("action=evade", "action=strafe") for row in self.rows],
        ]:
            with self.subTest(rows=rows), self.assertRaises(SystemExit), contextlib.redirect_stdout(io.StringIO()):
                replay(rows)


if __name__ == "__main__":
    unittest.main()
