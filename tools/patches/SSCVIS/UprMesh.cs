using System;
using UnityEngine;

namespace SSCVIS
{
	public class UprMesh
	{
		[Flags]
		public enum Flags
		{
			Clear = 0,
			Vertices = 1,
			UV0 = 2,
			UV1 = 4,
			VCols = 8,
			Dynamic = 0x10
		}

		public GameObject go;
		public MeshFilter mf;
		public MeshRenderer mr;
		public int iVertCount;
		public Flags iFlags;
		public Material mat;
		public Vector3[] verts;
		public Vector2[] UV0;
		public Vector2[] UV1;
		public Color32[] cols;

		public void InitMaterial(string shader)
		{
			Shader sh = !string.IsNullOrEmpty(shader) ? Shader.Find(shader) : null;
			if (sh == null)
				sh = Shader.Find("Universal Render Pipeline/Lit") ?? Shader.Find("Standard") ?? Shader.Find("Unlit/Texture") ?? Shader.Find("Sprites/Default");
			if (sh != null)
				mat = new Material(sh);
			if (mr != null && mat != null)
				mr.sharedMaterial = mat;
		}

		public void SetTexture(string name, string filename)
		{
			if (mat == null || string.IsNullOrEmpty(name) || string.IsNullOrEmpty(filename))
				return;
			Texture2D tex = Resources.Load<Texture2D>(filename);
			if (tex == null)
				tex = Resources.Load<Texture2D>(filename.ToLowerInvariant());
			if (tex != null)
				mat.SetTexture(name, tex);
		}

		public void SetColour(string name, Color col)
		{
			if (mat != null && !string.IsNullOrEmpty(name))
				mat.SetColor(name, col);
		}

		public void Apply()
		{
			if (mf == null)
				return;
			Mesh mesh = mf.sharedMesh;
			if (mesh == null)
			{
				mesh = new Mesh();
				mf.sharedMesh = mesh;
			}
			if (verts != null && (iFlags & Flags.Vertices) != 0)
			{
				mesh.Clear();
				mesh.vertices = verts;
				int count = iVertCount > 0 ? iVertCount : verts.Length;
				int[] tris = new int[(count / 4) * 6];
				int t = 0;
				for (int i = 0; i + 3 < count; i += 4)
				{
					tris[t++] = i;
					tris[t++] = i + 1;
					tris[t++] = i + 2;
					tris[t++] = i;
					tris[t++] = i + 2;
					tris[t++] = i + 3;
				}
				mesh.triangles = tris;
			}
			if (UV0 != null && (iFlags & Flags.UV0) != 0)
				mesh.uv = UV0;
			if (UV1 != null && (iFlags & Flags.UV1) != 0)
				mesh.uv2 = UV1;
			if (cols != null && (iFlags & Flags.VCols) != 0)
				mesh.colors32 = cols;
			mesh.RecalculateNormals();
			mesh.RecalculateBounds();
		}
	}
}
