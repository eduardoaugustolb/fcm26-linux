using UnityEngine;

namespace SSCEngine
{
	public class Pitch
	{
		public static Vector3 PosFromDirectorCoord(Vector2Int coord)
		{
			return PosFromDirectorCoord(coord.x, coord.y);
		}

		public static Vector3 PosFromDirectorCoord(int ix, int iy)
		{
			float nx = (float)(ix - 10) / 21f;
			float nz = (float)(iy - 14) / 29f;
			return new Vector3(nx * (GetRight() * 2f), 0f, nz * (GetTop() * 2f));
		}

		public static float GetTop() => UMaths.YARDS(58f);

		public static float GetBottom() => UMaths.YARDS(-58f);

		public static float GetLeft() => UMaths.YARDS(-38f);

		public static float GetRight() => UMaths.YARDS(38f);

		public static Vector3 GetRandom(float scale = 1f)
		{
			float x = Random.Range(GetLeft() * scale, GetRight() * scale);
			float z = Random.Range(GetBottom() * scale, GetTop() * scale);
			return new Vector3(x, 0f, z);
		}
	}
}
