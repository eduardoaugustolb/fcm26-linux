import { describe, expect, test } from "bun:test";
import { parseObj } from "../src/render3d";

describe("parseObj", () => {
  test("parses vertices and triangulates quads", () => {
    const obj = `
      v 0 0 0
      v 1 0 0
      v 1 1 0
      v 0 1 0
      f 1 2 3 4
    `;
    const mesh = parseObj(obj);
    expect(mesh.count).toBe(6);
    expect(mesh.positions.length).toBe(18);
    expect(mesh.normals.length).toBe(18);
  });
});
