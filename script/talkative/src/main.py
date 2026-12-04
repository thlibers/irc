#!/usr/bin/env python3
## @file main.py
#  @brief Standalone launcher for the talkative load-test tool.
#
#  Allows the tool to also be run directly with `python main.py`.
#  It simply delegates to talkative.main().

import os
import sys

from talkative import main

if __name__ == "__main__":
	main()
