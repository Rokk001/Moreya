"""Compile the actual map-listing/loading header gates, including supplied saves.

Run in the Windows developer environment with optional --save paths.
--source-ref HEAD tests the committed loader before a working-tree correction.
This does not start a game or exercise the later entity deserializers.
"""
import argparse
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--source-ref")
parser.add_argument("--save", action="append", default=[])
args = parser.parse_args()
path = "source/gamemap/MapHandler.cpp"
source = (subprocess.check_output(["git", "show", f"{args.source_ref}:{path}"], cwd=root, text=True)
          if args.source_ref else (root / path).read_text(encoding="utf-8"))
helper = (root / "source/utils/Helper.cpp").read_text(encoding="utf-8")
reader = helper[helper.index("    bool readFile("):helper.index("    bool readNextLineNotEmpty(")]
cmake = (root / "CMakeLists.txt").read_text(encoding="utf-8")
version = ".".join(re.search(r"set\(" + name + r"\s+(\d+)\)", cmake).group(1)
                   for name in ["OD_MAJOR_VERSION", "OD_MINOR_VERSION", "OD_PATCH_LEVEL"])


def header(function):
    start = source.index("    levelFile >> nextParam;", source.index(function))
    info = source.index('if (nextParam != "[Info]")', start)
    end = source.index("return false;", info) + len("return false;")
    following = end
    while source[following].isspace():
        following += 1
    if source[following] == "}":
        end = following + 1
    return source[start:end]


probe = r'''
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
// The production reader finds files and own rows through the header-only lookup part of ContentPackages
#include "utils/ContentPackages.h"
#define OD_LOG_WRN(message) ((void)0)
#define OD_LOG_ERR(message) ((void)0)
namespace ODApplication { const std::string VERSIONSTRING="OpenDungeons_Version:VERSION.1"; const std::string VERSION="VERSION"; }
namespace Helper { std::string toString(int value) { return std::to_string(value); } READER }
void setLoadError(const std::string&) {}
// The load errors are text references of the language files
namespace Translation { std::string makeReference(const std::string& key, const std::map<std::string, std::string>&) { return "@" + key; } }
HELPERFUNCTION
bool load(std::stringstream& levelFile) { const std::string fileName="probe"; std::string nextParam; LOAD return true; }
bool list(std::stringstream& levelFile) { std::string nextParam; LIST return true; }
//! \brief Checks stable level formats with a numbered build and rejects unsupported headers.
int main(int argc,char** argv) {
 int checks=0,failures=0;
 auto check=[&](bool result,const std::string& label){++checks;if(!result){++failures;std::cerr<<"FAIL "<<label<<"\n";}};
 for(const std::string& version:{ODApplication::VERSIONSTRING,std::string("OpenDungeons_Version:0.7.1"),std::string("OpenDungeons_Version:0.7.2"),std::string("OpenDungeons_Version:0.7.4"),
     std::string("OpenDungeons_Version:0.6.0"),std::string("OpenDungeons_Version:99.0.0"),std::string("invalid")}) {
  const bool supported=version==ODApplication::VERSIONSTRING || version=="OpenDungeons_Version:0.7.1" || version=="OpenDungeons_Version:0.7.2" || version=="OpenDungeons_Version:0.7.4";
  for(bool validInfo:{false,true}) {
   std::stringstream input(version+(validInfo?"\n[Info]\n":"\n[Broken]\n"));
   check(load(input)==(supported && validInfo),"loader: "+version);
   input.clear();input.seekg(0);
   check(list(input)==(supported && validInfo),"listing: "+version);
  }
 }
 for(int i=1;i<argc;++i) {
  std::stringstream input;check(Helper::readFile(argv[i],input,true),"actual save is readable");
  check(load(input),"actual saved-game header passes loader");
  input.clear();input.seekg(0);check(list(input),"actual saved-game header passes listing");
 }
 std::cout<<"CHECKS="<<checks<<" FAILURES="<<failures<<"\n";return failures?1:0;
}
'''
probe = probe.replace("OpenDungeons_Version:VERSION", "OpenDungeons_Version:" + version)
helper_start = source.index("bool isSupportedVersionHeader(")
helper_function = source[helper_start:source.index(chr(10) + "}" + chr(10), helper_start) + 3]
probe = probe.replace("HELPERFUNCTION", helper_function)
probe = probe.replace("LOAD", header("bool readGameMapFromFile("))
probe = probe.replace("LIST", header("bool getMapInfo("))
probe = probe.replace("READER", reader)
with tempfile.TemporaryDirectory(prefix="map-version-") as directory:
    work = Path(directory)
    cpp = work / "check.cpp"
    cpp.write_text(probe, encoding="utf-8")
    executable = work / "check.exe"
    subprocess.run(["cl", "/nologo", "/EHsc", "/std:c++17", f"/I{root / 'source'}", str(cpp), f"/Fe:{executable}"],
                   cwd=work, check=True)
    subprocess.run([str(executable), str(root / "levels/skirmish/TestItemsPotions.level"), *args.save], check=True)
