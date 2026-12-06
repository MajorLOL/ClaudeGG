"""The file that the C++ port of collection.py is tested against is what collection.py answers now.  If this
fails, collection.py changed: run  python3 tools/make_collection_golden.py  and port the change to
SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonGoCollection.cpp (its test then says what differs)."""
import os
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, "..", "tools", "make_collection_golden.py")


class CollectionGolden(unittest.TestCase):
    def test_the_golden_file_is_current(self):
        done = subprocess.run([sys.executable, TOOL, "--check"], capture_output=True)
        self.assertEqual(done.returncode, 0, done.stdout.decode() + done.stderr.decode())


if __name__ == "__main__":
    unittest.main()
