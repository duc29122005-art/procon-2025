import json 


def main() -> None:
    path = "output.json"
    with open(path, "r") as file:
        data = json.load(file)
        print(len(data["ops"]))

if __name__ == "__main__":
    main()