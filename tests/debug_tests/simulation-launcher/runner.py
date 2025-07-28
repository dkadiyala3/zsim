import argparse
import itertools
import os
import subprocess

from concurrent.futures import ThreadPoolExecutor, as_completed
from dataclasses import dataclass
from pathlib import Path
from typing import Sequence

# ----------------------------------------------------

_BENCHMARKS = ["masstree", "shore"]

_CXL_UTILITY = [10, 100]

_CXL_ACCOL = [
    0.0,
    0.05,
    1.0,
]

# ----------------------------------------------------


@dataclass
class RunConfig:
    id: int
    benchmark: str
    utility: float
    allocation: float
    scripts_dir: Path
    runs_dir: Path
    master_configs_dir: Path
    
    
    def get_run_directory(self) -> Path:
        return self.runs_dir / self.benchmark / str(self.utility) / str(self.allocation)


def get_all_run_configs(
    scripts_dir: Path, runs_dir: Path, master_configs_dir: Path
) -> Sequence[RunConfig]:
    runs = []
    index = 0
    for b, u, a in itertools.product(_BENCHMARKS, _CXL_UTILITY, _CXL_ACCOL):
        runs.append(
            RunConfig(
                id=index,
                benchmark=b,
                utility=u,
                allocation=a,
                scripts_dir=scripts_dir,
                runs_dir=runs_dir,
                master_configs_dir=master_configs_dir,
            )
        )
        index += 1
    return runs


def run_config(config: RunConfig) -> int:
    command = f"python3.7 single_run.py \
--benchmark {config.benchmark} \
--utility {config.utility} \
--allocation {config.allocation} \
--scripts-dir {config.scripts_dir} \
--runs-dir {config.runs_dir} \
--master-configs-dir {config.master_configs_dir}"

    print(f'Running[{config.id}]: {command}')
    process = subprocess.Popen(
        command.split(),
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        bufsize=1,
        env={"PYTHONUNBUFFERED": "1"},
    )
    process.wait()
    return process.returncode

def main(args: argparse.Namespace) -> None:
    configs = get_all_run_configs(
        scripts_dir=os.path.abspath(args.scripts_dir),
        runs_dir=os.path.abspath(args.runs_dir),
        master_configs_dir=os.path.abspath(args.master_configs_dir),
    )
    print(f"Total of {len(configs)} runs.")

    with ThreadPoolExecutor(max_workers=args.max_workers) as executor:
        futures = {executor.submit(run_config, config): config.id for config in configs}
        for future in as_completed(futures):
            fid = futures[future]
            print(f'{fid} complete.')
        executor.shutdown()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--runs-dir", type=str, required=True, help="Run directory.")
    parser.add_argument(
        "--master-configs-dir",
        type=str,
        help="Scripts directory.",
        default=os.path.join(os.getcwd(), "master"),
    )
    parser.add_argument(
        "--scripts-dir",
        type=str,
        help="Scripts directory.",
        default=os.path.join(os.getcwd(), "scripts"),
    )
    parser.add_argument(
        "--max-workers", type=int, default=10, help="Maximum number of processes."
    )
    args = parser.parse_args()
    main(args)
