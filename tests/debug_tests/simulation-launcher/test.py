import os
import random
import time
import argparse


def do_test(timeout):
    count = 0
    while True:
        choice = random.randint(0, 100)
        if choice % 16 == 13:
            print(f"{os.getpid()}: error")
        else:
            print(f"{os.getpid()}: alive")
        time.sleep(1)
        count += 1
        if count > timeout:
            break


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("-i", type=int, help="timeout value", default=5)
    args = parser.parse_args()
    do_test(args.i)