"""The file that the C++ port of the steps on the phone is tested against is what gamebot.py does now for "Your Pokémon and teams".  If this
fails, gamebot.py changed: run  python3 tools/make_teams_golden.py  and port the change to
SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonGoTeams.cpp (its test then says what differs)."""
import os
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, "..", "tools", "make_teams_golden.py")


class TeamsGolden(unittest.TestCase):
    def test_the_golden_file_is_current(self):
        done = subprocess.run([sys.executable, TOOL, "--check"], capture_output=True)
        self.assertEqual(done.returncode, 0, done.stdout.decode() + done.stderr.decode())


if __name__ == "__main__":
    unittest.main()
