//------------------------------------------------------------------------------------------------
//! The canopy on the ground (FIREFORCE, Charles 2026-12-07: "collapse and stay"). At touchdown every machine but a dedicated
//! server swaps Pronto's flying canopy for this one: the same T10 cloth (Assets/Collapse, made by FIREFORCE's
//! tools/chute-probe/chutegen.py --pronto from Pronto's own mesh), which deflates and lies down over COLLAPSE_S. Its four risers
//! ride his shoulders through the landing roll down to where he lies prone, so the lines go down with him.
//! It is a local entity on each machine, laid on the ground plane under where the cloth will end (Settle), tilted to the slope as
//! it comes down (Tilt), and it presses the grass flat under it as vehicles do (Press). While he is pinned (he has not released
//! the canopy) and the wind drags him, it moves with him (Follow). It stays until KEEP newer ones have landed: canopies on the
//! ground are cleaned up later, like vehicles (Charles).
//! Not seen by a player who joins after it landed (local entities).
//------------------------------------------------------------------------------------------------
class Pronto_GroundCanopy : Managed
{
	static const ResourceName PREFAB = "{6C7FB986E12B8F46}Assets/Collapse/Pronto_T10Canopy.et";
	static const float COLLAPSE_S = 6;     //!< the collapse clip's length (180 frames at 30)
	static const int KEEP = 24;            //!< canopies left lying on this machine; the oldest goes (invented)
	static const float NEAR_M = 40;        //!< grass is pressed only this close to the camera (as BWPV_GrassHold)
	static const float FOOT_R = 7;         //!< every bone ends within this of the canopy origin
	static const float LIFT_CLEAR = 0.02;  //!< lowest point of the cloth kept this far above the real ground
	static const float LIFT_MAX = 0.3;     //!< never lifted more (it would float)
	static const float TILT_MAX_DEG = 35;  //!< steeper than this it lies level (invented: the fit is off, or it is a cliff)

	protected static ref array<ref Pronto_GroundCanopy> s_aAll;
	protected static ref Resource s_Prefab;
	protected static ref array<vector> s_aFoot;     //!< where the collapse ends, entity space (chutegen collapse_foot.txt)
	protected static ref array<string> s_aPress;
	protected static bool s_bTicking;
	protected static GenericTerrainEntity s_Terrain;

	protected IEntity m_Ent;
	protected vector m_vO;            //!< laid origin
	protected vector m_vNrm;          //!< ground normal there
	protected vector m_vFwd;          //!< heading (horizontal), the canopy's +Z
	protected float m_fBorn;          //!< world time (s)
	protected IEntity m_Man;          //!< followed while not null
	protected vector m_vManAt;        //!< where he was when laid
	protected ref array<vector> m_aPts;   //!< press points once the cloth has settled

	//------------------------------------------------------------------------------------------------
	//! Lay one where canopy is now, his risers on man's shoulders. Null on a dedicated server or if it cannot be spawned.
	static Pronto_GroundCanopy Lay(IEntity canopy, IEntity man)
	{
		if (System.IsConsoleApp() || !canopy)
			return null;
		if (!s_Prefab)
			s_Prefab = Resource.Load(PREFAB);
		if (!s_Prefab || !s_Prefab.IsValid())
		{
			Print("[Parachute] ground canopy prefab missing", LogLevel.ERROR);
			return null;
		}
		Pronto_GroundCanopy g = new Pronto_GroundCanopy();
		if (!g.Spawn(canopy, man))
			return null;
		if (!s_aAll)
			s_aAll = {};
		s_aAll.Insert(g);
		while (s_aAll.Count() > KEEP)
		{
			s_aAll[0].Remove();
			s_aAll.RemoveOrdered(0);
		}
		if (!s_bTicking)
		{
			s_bTicking = true;
			GetGame().GetCallqueue().CallLater(Tick, 0, true);
		}
		return g;
	}

	//! He has released it (or is gone): it stays where it is.
	void StopFollow()
	{
		m_Man = null;
	}

	//! The spawned cloth (tests).
	IEntity TestEntity()
	{
		return m_Ent;
	}

	//! The canopy's own +Z on the ground: where the cloth lies from him, the way the wind drags him.
	vector Heading()
	{
		return m_vFwd;
	}

	protected void Remove()
	{
		if (m_Ent)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Ent);
		m_Ent = null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Spawn(IEntity canopy, IEntity man)
	{
		if (!s_aFoot)
			s_aFoot = {
			Vector(-1.859, 0.255, 6.356), Vector(-2.323, 0.273, 5.882), Vector(-3.073, 0.550, 4.369), Vector(-2.386, 0.050, 3.139),
			Vector(-2.298, 0.050, 3.355), Vector(-2.525, 0.322, 5.888), Vector(-2.930, 0.573, 4.447), Vector(-1.919, 0.170, 3.057),
			Vector(-1.220, 0.050, 2.941), Vector(-2.620, 0.326, 5.831), Vector(-2.956, 0.558, 4.534), Vector(-2.474, 0.177, 3.699),
			Vector(-2.751, 0.226, 3.768), Vector(-2.497, 0.318, 5.891), Vector(-2.902, 0.171, 5.342), Vector(-3.021, 0.182, 5.116),
			Vector(-3.345, 0.225, 4.798), Vector(-2.261, 0.212, 6.161), Vector(-2.644, 0.326, 5.854), Vector(-2.499, 0.319, 5.883),
			Vector(-2.933, 0.217, 5.597), Vector(-1.665, 0.304, 6.621), Vector(-1.590, 0.309, 6.713), Vector(-1.526, 0.253, 6.233),
			Vector(-1.936, 0.208, 6.141), Vector(-1.554, 0.309, 6.698), Vector(-0.587, 0.402, 7.162), Vector(-0.741, 0.380, 7.250),
			Vector(-1.057, 0.135, 7.615), Vector(-1.622, 0.308, 6.656), Vector(-0.272, 0.380, 7.112), Vector(0.394, 0.170, 6.852),
			Vector(0.188, 0.235, 7.183), Vector(-1.593, 0.309, 6.676), Vector(-0.068, 0.311, 7.024), Vector(1.321, 0.170, 6.275),
			Vector(1.545, 0.170, 6.017), Vector(-1.424, 0.305, 6.716), Vector(0.101, 0.202, 6.955), Vector(1.197, 0.050, 6.595),
			Vector(1.706, 0.050, 5.788), Vector(-1.634, 0.298, 6.512), Vector(-0.730, 0.265, 6.806), Vector(-0.726, 0.279, 6.725),
			Vector(0.215, 0.052, 6.646), Vector(-1.854, 0.270, 6.458), Vector(-1.589, 0.267, 6.622), Vector(-1.184, 0.158, 6.603),
			Vector(-0.942, 0.084, 6.365), Vector(-1.910, 0.229, 6.246), Vector(-2.106, 0.194, 6.151), Vector(-2.079, 0.108, 6.035),
			Vector(-1.959, 0.051, 5.848), Vector(-2.074, 0.201, 6.219), Vector(-2.423, 0.289, 5.719), Vector(-2.430, 0.212, 5.459),
			Vector(-2.579, 0.050, 5.191), Vector(-2.424, 0.304, 5.841), Vector(-2.907, 0.514, 4.634), Vector(-2.951, 0.394, 4.759),
			Vector(-2.944, 0.433, 4.551)
			};
		vector m[4];
		canopy.GetWorldTransform(m);
		vector fwd = Vector(m[2][0], 0, m[2][2]);
		if (fwd.LengthSq() < 0.0001)
			fwd = Vector(-m[1][0], 0, -m[1][2]);   // lying on its face: its up axis points back
		m_vFwd = fwd.Normalized();
		vector o = m[3];
		if (man)
		{
			// the seat holds him at the canopy origin; on the ground his feet are the origin
			o = man.GetOrigin();
			m_Man = man;
			m_vManAt = o;
		}
		m_vO = Settle(o, m_vNrm);
		m_fBorn = GetGame().GetWorld().GetWorldTime() * 0.001;

		EntitySpawnParams p = new EntitySpawnParams();
		p.TransformMode = ETransformMode.WORLD;
		vector bx, by, bz, bp;
		Basis(vector.Up, m_vO, bx, by, bz, bp);
		p.Transform[0] = bx;
		p.Transform[1] = by;
		p.Transform[2] = bz;
		p.Transform[3] = bp;
		m_Ent = GetGame().SpawnEntityPrefabLocal(s_Prefab, GetGame().GetWorld(), p);
		if (!m_Ent)
		{
			Print("[Parachute] ground canopy spawn failed", LogLevel.ERROR);
			return false;
		}
		vector cm[4];
		canopy.GetWorldTransform(cm);
		Print(string.Format("[Parachute] ground canopy laid at %1 (canopy %2, slope %3 deg)", m_vO, cm[3], (Math.Acos(m_vNrm[1]) * Math.RAD2DEG).ToString(4, 1)));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static void Tick()
	{
		if (!s_aAll || s_aAll.IsEmpty())
		{
			s_bTicking = false;
			GetGame().GetCallqueue().Remove(Tick);
			return;
		}
		float now = GetGame().GetWorld().GetWorldTime() * 0.001;
		vector eye;
		CameraBase cam = GetGame().GetCameraManager().CurrentCamera();
		if (cam)
			eye = cam.GetOrigin();
		foreach (Pronto_GroundCanopy g : s_aAll)
		{
			g.Frame(now, eye, cam != null);
		}
	}

	protected void Frame(float now, vector eye, bool hasEye)
	{
		if (!m_Ent)
			return;
		float age = now - m_fBorn;
		bool moved = Follow();
		if (age < COLLAPSE_S + 1 || moved)
			Tilt(age);
		if (hasEye)
			Press(age, eye, moved);
	}

	//! While he is pinned: the canopy keeps its place relative to him (the wind drags them both). True if it moved.
	protected bool Follow()
	{
		if (!m_Man)
			return false;
		vector d = m_Man.GetOrigin() - m_vManAt;
		d[1] = 0;
		if (d.LengthSq() < 0.0004)
			return false;
		m_vManAt = m_vManAt + d;
		vector o = m_vO + d;
		o[1] = m_vO[1] + GetGame().GetWorld().GetSurfaceY(o[0], o[2]) - GetGame().GetWorld().GetSurfaceY(m_vO[0], m_vO[2]);
		m_vO = o;
		m_aPts = null;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Grass pressed flat under the cloth, as vehicles do: a circle under each cloth bone near the ground, every frame (a press
	//! lasts one frame), only within NEAR_M of the camera.
	protected void Press(float age, vector eye, bool moved)
	{
		if (vector.DistanceSq(eye, m_vO) > (NEAR_M + FOOT_R) * (NEAR_M + FOOT_R) || !m_Ent.GetAnimation())
			return;
		if (!s_aPress)
		{
			s_aPress = {"Apex"};
			for (int k = 0; k < 30; k += 2)
			{
				string n = k.ToString(2);
				s_aPress.Insert("Crown_" + n);
				s_aPress.Insert("Mid_" + n);
				s_aPress.Insert("Low_" + n);
				s_aPress.Insert("Skirt_" + n);
			}
		}
		if (!s_Terrain)
		{
			TraceParam tp = new TraceParam();
			tp.Start = m_vO + Vector(0, 5, 0);
			tp.End = m_vO - Vector(0, 5, 0);
			tp.Flags = TraceFlags.WORLD;
			GetGame().GetWorld().TraceMove(tp, null);
			s_Terrain = GenericTerrainEntity.Cast(tp.TraceEnt);
			if (!s_Terrain)
				return;
		}
		array<vector> pts = m_aPts;
		if (!pts)
		{
			pts = {};
			Animation anim = m_Ent.GetAnimation();
			foreach (string b : s_aPress)
			{
				vector bm[4];
				anim.GetBoneMatrix(anim.GetBoneIndex(b), bm);
				vector w = m_Ent.CoordToParent(bm[3]);
				if (w[1] - GetGame().GetWorld().GetSurfaceY(w[0], w[2]) < 0.6)
					pts.Insert(w);
			}
			if (age > COLLAPSE_S + 0.3 && !moved)
				m_aPts = pts;
		}
		float near2 = NEAR_M * NEAR_M;
		foreach (vector q : pts)
		{
			if (vector.DistanceSq(eye, q) <= near2)
				s_Terrain.AffectFoliageCircle(q, vector.Zero, 3.0, 2.2, 2.0, 0.5, true, false);   // the walking press (BWPV_GrassPress)
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Up axis eased from straight up onto the slope over the first 4 s (while the cloth is still tall a tilt would swing it).
	protected void Tilt(float age)
	{
		float w = Math.Clamp((age - 0.3) / 3.7, 0, 1);
		w = w * w * (3 - 2 * w);
		vector x, y, z, p;
		Basis((vector.Up * (1 - w) + m_vNrm * w).Normalized(), m_vO, x, y, z, p);
		vector m[4] = {x, y, z, p};
		m_Ent.SetWorldTransform(m);
		m_Ent.Update();
	}

	protected static vector Cross(vector a, vector b)
	{
		return Vector(a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]);
	}

	//! Up along nrm, heading kept.
	protected void Basis(vector nrm, vector o, out vector x, out vector y, out vector z, out vector p)
	{
		x = Cross(nrm, m_vFwd).Normalized();
		y = nrm;
		z = Cross(x, nrm);
		p = o;
	}

	//! Least-squares ground plane round o: 25 samples within FOOT_R, and the points at offs (horizontal) where the cloth will
	//! end. The collapsed cloth lies in a narrow strip, so its points alone leave the tilt across it unfixed (a 75 degree plane on
	//! flat ground, Workbench 2026-12-07): the disc holds it. Returns its normal (level if steeper than TILT_MAX_DEG); h0 = its
	//! height at o.
	protected static vector GroundPlane(vector o, out float h0, array<vector> offs = null)
	{
		BaseWorld wd = GetGame().GetWorld();
		array<vector> s = {};
		if (offs)
			s.Copy(offs);
		s.Insert(vector.Zero);
		for (int ring = 1; ring <= 2; ring++)
		{
			for (int k = 0; k < 12; k++)
			{
				float ang = k * 30 * Math.DEG2RAD;
				float r = FOOT_R * ring * 0.5;
				s.Insert(Vector(r * Math.Cos(ang), 0, r * Math.Sin(ang)));
			}
		}
		float xx, xz, zz, sx, sz, xy, zy, sy;
		float n = s.Count();
		foreach (vector d : s)
		{
			float y = wd.GetSurfaceY(o[0] + d[0], o[2] + d[2]) - o[1];
			xx += d[0] * d[0]; xz += d[0] * d[2]; zz += d[2] * d[2];
			sx += d[0]; sz += d[2];
			xy += d[0] * y; zy += d[2] * y; sy += y;
		}
		float det = xx * (zz * n - sz * sz) - xz * (xz * n - sz * sx) + sx * (xz * sz - zz * sx);
		if (Math.AbsFloat(det) < 1e-6)
		{
			h0 = wd.GetSurfaceY(o[0], o[2]);
			return vector.Up;
		}
		float a = (xy * (zz * n - sz * sz) - xz * (zy * n - sz * sy) + sx * (zy * sz - zz * sy)) / det;
		float b = (xx * (zy * n - sz * sy) - xy * (xz * n - sz * sx) + sx * (xz * sz - zz * sx)) / det;
		float c = (xx * (zz * sy - sz * zy) - xz * (xz * sy - sx * zy) + xy * (xz * sz - zz * sx)) / det;
		h0 = o[1] + c;
		vector nrm = Vector(-a, 1, -b).Normalized();
		if (nrm[1] < Math.Cos(TILT_MAX_DEG * Math.DEG2RAD))
		{
			h0 = wd.GetSurfaceY(o[0], o[2]);
			return vector.Up;
		}
		return nrm;
	}

	//! Where to lay it: the plane under where the cloth will end (twice: the footprint moves as the plane tilts), then lifted
	//! just enough that no end point is inside a bump (at most LIFT_MAX).
	protected vector Settle(vector o, out vector nrm)
	{
		BaseWorld wd = GetGame().GetWorld();
		float h0;
		nrm = GroundPlane(o, h0);
		o[1] = h0;
		vector x, y, z, p;
		for (int it = 0; it < 2; it++)
		{
			Basis(nrm, o, x, y, z, p);
			array<vector> offs = {};
			foreach (vector f : s_aFoot)
			{
				vector w = x * f[0] + y * f[1] + z * f[2];
				offs.Insert(Vector(w[0], 0, w[2]));
			}
			nrm = GroundPlane(o, h0, offs);
			o[1] = h0;
		}
		Basis(nrm, o, x, y, z, p);
		float low = 1e9;
		foreach (vector f2 : s_aFoot)
		{
			vector q = x * f2[0] + y * f2[1] + z * f2[2] + o;
			low = Math.Min(low, q[1] - wd.GetSurfaceY(q[0], q[2]));
		}
		o[1] = o[1] + Math.Clamp(LIFT_CLEAR - low, 0, LIFT_MAX);
		return o;
	}
}
