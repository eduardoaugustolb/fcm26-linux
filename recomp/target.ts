export const builds = {
  armv7: {
    sha256: "e9bfbf43f857f7259ee29f200216074ff8b6236ca13d98e593f2ccb42d4ebbb8", image: 0xed1000,
    sliceHash: "518d3732ee82c77a2a456422aa698d65b488e842f4f965b340b17fa668ec3734",
  },
  arm64: {
    sha256: "3a601ae11e68437054730838ec62e14bc067566186dd3cb2114ce49dc822599a", image: 0x1e7a000,
    sliceHash: "f4d58a73818df00f4f72ff3fda1539327810d2ccb020cb22272ab19df70a3dd7",
  },
};
export type Arch = keyof typeof builds;

// Offsets within the two code images. CatchupMod on ARMv7 includes its PC-relative literal.
export const routines = [
  { name: "Pause", armv7: [0x2a0, 16], arm64: [0x834, 16], cases: 65536 },
  { name: "GetMatchTime", armv7: [0xb848, 84], arm64: [0x62f4, 88], cases: 131072 },
  { name: "CatchupMod", armv7: [0xb918, 120], arm64: [0x63c8, 68], cases: 131072 },
  { name: "IsPaused", armv7: [0xb990, 20], arm64: [0x640c, 16], cases: 65536 },
] as const;
