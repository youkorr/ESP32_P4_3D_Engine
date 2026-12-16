import sys, pathlib
here=pathlib.Path(__file__).resolve().parent
sys.path.insert(0,str(here.parents[1]/"examples/papp"))
import papp_common
papp_common.build("vesper",str(here),["main.c","flight.c","../../build/plates.c"])
