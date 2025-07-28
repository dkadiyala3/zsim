import argparse
from test import do_test

parser = argparse.ArgumentParser()
parser.add_argument("--benchmark", type=str, help="Name of the benchmark.")
parser.add_argument("--utility", type=float, help="Utility.")
parser.add_argument("--allocation", type=float, help="Allocation.")
parser.add_argument("--scripts-dir", type=str, help="Scripts directory.")
parser.add_argument("--runs-dir", type=str, help="Runs directory.")
parser.add_argument("--master-configs-dir", type=str, help="Master configs directory.")
args = parser.parse_args()


do_test(30)
