using System;
using System.Collections.Generic;
using System.IO;
using UnityEngine;

namespace SSCVIS
{
	public class HighlightsDB
	{
		public enum Outcome { Invalid = -1, Goal = 0, Miss = 1, Save = 2, PenAwarded = 3, ShotBlocked = 4, OffsideGoal = 5, Count = 6 }

		[Flags]
		public enum Action { Shot = 1, ShotLong = 2, Header = 4, Penalty = 8, FreeKick = 0x10, DivingHeader = 0x20, Any = 0xFF }

		public enum BuildUp { Open = 1, Cross = 2, Through = 4, LongBall = 8, Corner = 16, FreeKick = 32, Penalty = 64, Tackle = 128, Any = 255 }

		public enum Quality { Clean = 1, OffGK = 2, Rebound = 4, Scrappy = 8, Corner = 16, OwnGoal = 32, OneVOne = 64, Any = 255 }

		public class THDBEntry
		{
			public string sName;
			public byte iAction;
			public byte iBuildUp;
			public byte iQuality;
			public Outcome Outcome;
		}

		public class HightLightOutcome
		{
			public Outcome Outcome;
			public int entryCount;
			public THDBEntry[] entries;
		}

		public HightLightOutcome[] outcomes;

		public static HightLightOutcome ReadOutcomeData(BinaryReader br, Outcome outcome)
		{
			HightLightOutcome ho = new HightLightOutcome { Outcome = outcome };
			if (br == null) return ho;
			int count = br.ReadInt32();
			ho.entryCount = count;
			ho.entries = new THDBEntry[Mathf.Max(0, count)];
			for (int i = 0; i < count; i++)
			{
				ho.entries[i] = new THDBEntry
				{
					sName = br.ReadString(),
					iAction = br.ReadByte(),
					iBuildUp = br.ReadByte(),
					iQuality = br.ReadByte(),
					Outcome = outcome
				};
			}
			return ho;
		}

		private HighlightsDB()
		{
			outcomes = new HightLightOutcome[(int)Outcome.Count];
		}

		public static HighlightsDB Load()
		{
			HighlightsDB db = new HighlightsDB();
			TextAsset asset = Resources.Load<TextAsset>("SSC/HDB/HDB");
			if (asset == null || asset.bytes == null || asset.bytes.Length == 0)
				return db;
			using (MemoryStream ms = new MemoryStream(asset.bytes))
			using (BinaryReader br = new BinaryReader(ms))
			{
				for (int i = 0; i < (int)Outcome.Count && ms.Position < ms.Length; i++)
					db.outcomes[i] = ReadOutcomeData(br, (Outcome)i);
			}
			return db;
		}

		public THDBEntry Find(string name)
		{
			if (outcomes == null || string.IsNullOrEmpty(name)) return null;
			for (int i = 0; i < outcomes.Length; i++)
			{
				HightLightOutcome o = outcomes[i];
				if (o == null || o.entries == null) continue;
				for (int j = 0; j < o.entries.Length; j++)
					if (o.entries[j] != null && o.entries[j].sName == name)
						return o.entries[j];
			}
			return null;
		}

		public List<THDBEntry> Search(Outcome o, Action a, BuildUp bu, Quality q)
		{
			List<THDBEntry> result = new List<THDBEntry>();
			int idx = (int)o;
			if (outcomes == null || idx < 0 || idx >= outcomes.Length || outcomes[idx] == null || outcomes[idx].entries == null)
				return result;
			byte am = (byte)a, bum = (byte)bu, qm = (byte)q;
			THDBEntry[] entries = outcomes[idx].entries;
			for (int i = 0; i < entries.Length; i++)
			{
				THDBEntry e = entries[i];
				if (e == null) continue;
				if ((e.iAction & am) != 0 && (e.iBuildUp & bum) != 0 && (e.iQuality & qm) != 0)
					result.Add(e);
			}
			return result;
		}

		public void MatchAllQuality(List<THDBEntry> list, Quality q)
		{
			if (list == null) return;
			byte qm = (byte)q;
			list.RemoveAll(e => e == null || (e.iQuality & qm) == 0);
		}
	}
}
