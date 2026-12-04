#!/usr/bin/env python3
## @file main.py
#  @brief Standalone launcher for the talkative load-test tool.
#
#  Allows the tool to also be run directly with `python main.py`.
#  It simply delegates to talkative.main().

import os
import sys


sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

import talkative

if __name__ == "__main__":
	talkative.main()
