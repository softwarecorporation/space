"""Delegate-only NSKeyedArchiver graphs and unsupported live objects/outlets."""
import plistlib
import sys

u = plistlib.UID


def descriptor(cls, *parents):
    return {"$classname": cls, "$classes": [cls, *parents, "NSObject"]}


objects = ["$null", {"$class": u(9), "NSRoot": u(2), "NSConnections": u(4)},
           {"$class": u(10), "NSClassName": u(3)}, "NSApplication",
           {"$class": u(11), "NS.objects": [u(5)]},
           {"$class": u(12), "NSSource": u(2), "NSDestination": u(6), "NSLabel": u(7)},
           {"$class": u(10), "NSClassName": u(8)}, "delegate", "LaunchObserver",
           descriptor("NSIBObjectData"), descriptor("NSCustomObject"), descriptor("NSArray"),
           descriptor("NSNibOutletConnector", "NSNibConnector")]
top = {"IB.objectdata": u(1)}
if sys.argv[1:] == ["large"]:
    # Put the offset table past the entire guest stack without changing the live graph.
    objects.append(b'x' * 65536)
elif sys.argv[1:] == ["other-object"]:
    # The second child is a live menu, not an unused string in the UID table.
    objects[1].update(NSObjectsKeys=u(13), NSObjectsValues=u(14))
    objects.extend([{"$class": u(11), "NS.objects": [u(6), u(15)]},
                    {"$class": u(11), "NS.objects": [u(2), u(2)]},
                    {"$class": u(16)}, descriptor("NSMenu")])
elif sys.argv[1:] == ["other-outlet"]:
    objects[4]["NS.objects"].append(u(13))
    objects.extend([{**objects[5], "NSLabel": u(14)}, "mainMenu"])
elif sys.argv[1:] == ["renumbered"]:
    objects[1].update(NSObjectsKeys=u(13), NSObjectsValues=u(14))
    objects.extend([{"$class": u(11), "NS.objects": [u(6)]},
                    {"$class": u(11), "NS.objects": [u(2)]}, "unreferenced"])
    top["IB.systemFontUpdateVersion"] = 1

    def renumber(value):
        if isinstance(value, u):
            return u(len(objects) - value.data) if value.data else value
        if isinstance(value, list):
            return [renumber(item) for item in value]
        if isinstance(value, dict):
            return {k: renumber(v) for k, v in value.items()}
        return value

    top = renumber(top)
    objects = [objects[0], *[renumber(o) for o in reversed(objects[1:])]]
elif sys.argv[1:]:
    sys.exit("usage: make-nib.py [large|renumbered|other-object|other-outlet]")
plistlib.dump({"$version": 100000, "$archiver": "NSKeyedArchiver", "$objects": objects,
               "$top": top}, sys.stdout.buffer, fmt=plistlib.FMT_BINARY)
