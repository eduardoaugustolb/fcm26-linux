using UnityEngine;

namespace SSCVIS
{
	public class Pitch
	{
		public static UprMesh Create(int iLayer, float scale, SSCData.EWeather weather, SSCData.EPitch epitch, Color32 cHomeKitPrimary)
		{
			UprMesh mesh = new UprMesh();
			GameObject go = new GameObject("SSC_Pitch");
			go.layer = iLayer;
			mesh.go = go;
			mesh.mf = go.AddComponent<MeshFilter>();
			mesh.mr = go.AddComponent<MeshRenderer>();

			float halfX = 38f * scale * 1.15f;
			float halfZ = 58f * scale * 1.15f;
			mesh.verts = new Vector3[]
			{
				new Vector3(-halfX, 0.02f, -halfZ),
				new Vector3(-halfX, 0.02f, halfZ),
				new Vector3(halfX, 0.02f, halfZ),
				new Vector3(halfX, 0.02f, -halfZ)
			};
			mesh.UV0 = new Vector2[]
			{
				new Vector2(0f, 0f),
				new Vector2(0f, 8f),
				new Vector2(6f, 8f),
				new Vector2(6f, 0f)
			};
			mesh.UV1 = new Vector2[]
			{
				new Vector2(0f, 0f),
				new Vector2(0f, 1f),
				new Vector2(1f, 1f),
				new Vector2(1f, 0f)
			};
			mesh.iVertCount = 4;
			mesh.iFlags = UprMesh.Flags.Vertices | UprMesh.Flags.UV0 | UprMesh.Flags.UV1;
			mesh.InitMaterial("Standard");
			string grass = weather == SSCData.EWeather.Snow ? "ssc/Grass_SquarePhotSnow2" : "ssc/Grass_SquarePhotoB44";
			mesh.SetTexture("_MainTex", grass);
			mesh.SetColour("_Color", weather == SSCData.EWeather.Snow ? new Color(0.92f, 0.95f, 0.98f, 1f) : new Color(0.58f, 0.82f, 0.48f, 1f));
			if (mesh.mat != null)
			{
				mesh.mat.SetFloat("_Glossiness", 0.05f);
				mesh.mat.SetFloat("_Metallic", 0f);
			}
			mesh.Apply();

			CreatePitchLines(go.transform, iLayer, 38f * scale, 58f * scale);
			return mesh;
		}

		private static void CreatePitchLines(Transform parent, int layer, float halfX, float halfZ)
		{
			Material lineMat = null;
			Shader sh = Shader.Find("Unlit/Color") ?? Shader.Find("Standard");
			if (sh != null)
			{
				lineMat = new Material(sh);
				lineMat.color = new Color(0.96f, 0.97f, 0.96f, 1f);
			}
			float y = 0.08f;
			AddLine(parent, "Touchlines", layer, lineMat, new Vector3[]
			{
				new Vector3(-halfX, y, -halfZ),
				new Vector3(-halfX, y, halfZ),
				new Vector3(halfX, y, halfZ),
				new Vector3(halfX, y, -halfZ),
				new Vector3(-halfX, y, -halfZ)
			});
			AddLine(parent, "Halfway", layer, lineMat, new Vector3[]
			{
				new Vector3(-halfX, y, 0f),
				new Vector3(halfX, y, 0f)
			});
			// Center circle (radius 10 yards scaled)
			float r = halfX * (10f / 38f);
			Vector3[] circle = new Vector3[33];
			for (int i = 0; i <= 32; i++)
			{
				float a = (i / 32f) * Mathf.PI * 2f;
				circle[i] = new Vector3(Mathf.Cos(a) * r, y, Mathf.Sin(a) * r);
			}
			AddLine(parent, "CenterCircle", layer, lineMat, circle);
			// Penalty boxes
			float penX = halfX * (22f / 38f);
			float penZ = halfZ * (18f / 58f);
			AddLine(parent, "PenBoxSouth", layer, lineMat, new Vector3[]
			{
				new Vector3(-penX, y, -halfZ),
				new Vector3(-penX, y, -halfZ + penZ),
				new Vector3(penX, y, -halfZ + penZ),
				new Vector3(penX, y, -halfZ)
			});
			AddLine(parent, "PenBoxNorth", layer, lineMat, new Vector3[]
			{
				new Vector3(-penX, y, halfZ),
				new Vector3(-penX, y, halfZ - penZ),
				new Vector3(penX, y, halfZ - penZ),
				new Vector3(penX, y, halfZ)
			});
		}

		private static void AddLine(Transform parent, string name, int layer, Material mat, Vector3[] pts)
		{
			GameObject obj = new GameObject(name);
			obj.layer = layer;
			obj.transform.SetParent(parent, false);
			LineRenderer lr = obj.AddComponent<LineRenderer>();
			lr.useWorldSpace = false;
			lr.positionCount = pts.Length;
			lr.SetPositions(pts);
			lr.startWidth = 0.22f;
			lr.endWidth = 0.22f;
			if (mat != null)
				lr.sharedMaterial = mat;
			lr.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
			lr.receiveShadows = false;
		}
	}
}
