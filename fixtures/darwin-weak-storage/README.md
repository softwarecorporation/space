# ARC weak storage

`weak.m` is compiled with ARC against MacOSX10.12.sdk. It imports
`objc_initWeak`, `objc_storeWeak`, `objc_loadWeakRetained` and `objc_destroyWeak`
through ordinary weak-variable syntax. Its `WeakOwner` has a weak ivar layout
and a compiler-emitted `.cxx_destruct` that calls `objc_destroyWeak`.
`main.m` uses manual ownership so the test controls the last release.

Rebuild and compare the executable with:

```sh
bash fixtures/darwin-weak-storage/rebuild.sh /path/to/MacOSX10.12.sdk /path/to/output
```

Pack the executable as record 20, libSystem as 21 and libobjc as 24. Run each
command from the Space shell:

| Command | Expected behavior |
| --- | --- |
| `darwinrun weak good` | Exit 0. Stack, global and ivar cells contain zero **before** `-dealloc`. A retained load holds the object alive. Reassignment, repeated stores, nil assignment and explicit destruction leave no stale registrations. |
| `darwinrun weak worker` | Exit 0. The worker upgrades a main-stack referrer, main drops its owner, and the worker makes the final release. While the worker is inside `-dealloc`, main sees both a zero pointer and a nil retained load. |
| `darwinrun weak custom` | Exit 127 before registering an instance with overridden `-retain`. |
| `darwinrun weak edit` | Exit 127 before replacing the ownership method of a registered target. |
| `darwinrun weak readonly` | Exit 127 rather than writing into a string literal. |

This slice supports counted root-allocated referents. It does not synthesize
ownership for custom weak hooks, Class objects, tagged pointers or framework
singletons. A new cell must be aligned and in caller stack space, a root
allocation's instance bytes after its isa, or a loaded `__DATA,__data`, `__bss`
or `__common` section. Arbitrary malloc storage is not supported. As in the
native ARC ABI, the caller must destroy a cell before its storage expires.

The count page owns one list head between the OWR1 table and class-pair slots.
The object arena supplies one reusable record per high-water live referrer;
exhaustion refuses the operation. The implementation uses the method writer's
existing guest lock and root count, not a host weak-reference service. Neither
Spectacle nor its bundled Sparkle imports weak copy or move; these entry points
are not exported by this slice. Binding these imports does not prove app launch.
