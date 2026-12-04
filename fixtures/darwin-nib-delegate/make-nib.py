"""Make a binary keyed archive with two delegate outlets, only one on the root."""
import plistlib
import sys

U = plistlib.UID


def descriptor(name, *parents):
    return {"$classname": name, "$classes": [name, *parents, "NSObject"]}


objects = [
    "$null",
    {"$class": U(11), "NSRoot": U(2), "NSConnections": U(4)},
    {"$class": U(12), "NSClassName": U(3)},
    "NSApplication",
    {"$class": U(13), "NS.objects": [U(5), U(6)]},
    {"$class": U(14), "NSSource": U(7), "NSLabel": U(8), "NSDestination": U(2)},
    {"$class": U(14), "NSSource": U(2), "NSLabel": U(8), "NSDestination": U(7)},
    {"$class": U(12), "NSClassName": U(9)},
    "delegate",
    "OutletProbe",
    "UnusedDelegate",
    descriptor("NSIBObjectData"),
    descriptor("NSCustomObject"),
    descriptor("NSMutableArray", "NSArray"),
    descriptor("NSNibOutletConnector", "NSNibConnector"),
]
plistlib.dump({"$version": 100000, "$archiver": "NSKeyedArchiver", "$objects": objects,
               "$top": {"IB.objectdata": U(1)}}, sys.stdout.buffer, fmt=plistlib.FMT_BINARY)
