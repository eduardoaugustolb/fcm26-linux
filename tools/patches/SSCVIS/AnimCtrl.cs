namespace SSCVIS
{
	public class AnimCtrl
	{
		public Animation3D.AnimInfo AnimData;
		public int iFrame;
		public float fInterval;
		public bool finished;
		public Animation3D.EAnimation3D currentID;
		public float fProp;

		public void Start(Animation3D.EAnimation3D iID, bool start)
		{
			currentID = iID;
			finished = false;
			fProp = 0f;
			iFrame = 0;
			fInterval = 0f;
			if (Animation3D.animDB != null && (int)iID >= 0 && (int)iID < Animation3D.animDB.Length)
				AnimData = Animation3D.animDB[(int)iID];
		}

		public void Update(float fTick, int iDir)
		{
			if (AnimData == null || AnimData.length <= 0)
			{
				finished = true;
				return;
			}
			fInterval += fTick;
			fProp = fInterval / AnimData.length;
			if (fProp >= 1f)
			{
				fProp = 1f;
				finished = true;
			}
			iFrame = (int)(fProp * AnimData.length);
		}
	}
}
