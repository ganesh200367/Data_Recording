import json
import sys
from pathlib import Path

def main():
    if len(sys.argv) != 3:
        print("Please pass all arguments.")
        sys.exit(1)

    config_file = Path(sys.argv[1])
    new_date = sys.argv[2]

    with open(config_file, "r") as f:
        config = json.load(f)

    config["start_date"] = new_date
    config["end_date"] = new_date

    with open(config_file, "w") as f:
        json.dump(config, f, indent = 4)
    
    print("Date Updated")

if __name__ == "__main__":
    main()
