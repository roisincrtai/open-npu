import unittest
from tools.submodules import check


class DependencyTests(unittest.TestCase):
    def test_pins_and_push_guards(self):
        check()
