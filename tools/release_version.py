"""Pick the next patch number, reusing the tag on a rerun of the same merge."""
from pathlib import Path
import re
import subprocess

def parse(value):
    if not re.fullmatch(r"(?:0|[1-9][0-9]{0,4})(?:\.(?:0|[1-9][0-9]{0,4})){2}", value):
        raise ValueError("Expected a three-part numeric version")
    return tuple(map(int,value.split(".")))

def tags(*args):
    text=subprocess.check_output(["git","tag","--list","v*",*args],text=True)
    result=[]
    for tag in text.splitlines():
        try:
            result.append(parse(tag[1:]))
        except ValueError:
            continue
    return result

def select(floor,existing,current):
    if current:
        return max(current)
    latest=max(existing,default=None)
    if latest is None or floor>latest:
        return floor
    major,minor,patch=latest
    return major,minor,patch+1

if __name__=="__main__":
    floor=parse(Path("VERSION").read_text().strip())
    version=".".join(map(str,select(floor,tags(),tags("--points-at","HEAD"))))
    parse(version)
    if len(version)>15:
        raise ValueError("The version must fit the NACP field. Raise the release floor in VERSION.")
    print(version)
