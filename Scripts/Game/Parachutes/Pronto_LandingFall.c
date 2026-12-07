//------------------------------------------------------------------------------------------------
//! Parachute landing fall (FIREFORCE, Charles 2026-12-07: "Prep + roll"). One per jumper under a canopy, on every machine.
//!
//! From PREP_FROM_M above the ground he takes the prep (feet and knees together, knees a little bent, chin tucked, hands on the
//! risers): the graph's PLF pose blends in by Collective over PREP_RAMP_M. At touchdown the roll plays over ROLL_S (balls of
//! the feet, calf, thigh, hip, back, onto his right side): VehicleBrake runs 0..1 and picks the PLF clip's frames (Parachute.agf,
//! ChutePlfPose). The deployed canopy holds the get-out for ROLL_S meanwhile (Pronto_ParachuteDeployedEntity.m_fLandingHoldS).
//! Once he is out of the seat the weights go back to 0 and, on the machine that owns him, he goes prone, so he ends down and gets up
//! from there. No roll at MAX_DESCENT_MS or faster (that landing kills), or if he is dead or unconscious: Pronto's get-out as before.
//! Variables: an injected graph can only read ones vanilla player_main.agr has, so the PLF uses two only other vehicles set:
//! Collective (helicopters) and VehicleBrake (cars). Parachute.agr declares Collective, as it does CrankX/CrankY for the kicks.
//! The clip is made by FIREFORCE's tools/chute-probe/twist/plfgen.py from Pronto's hang clip.
//------------------------------------------------------------------------------------------------
class Pronto_LandingFall
{
	static const float PREP_FROM_M = 30;      //!< prep starts this high (invented, FIREFORCE docs/balance.md PLF_PREP_FROM_M)
	static const float PREP_RAMP_M = 5;       //!< and is fully in this much lower (invented)
	static const float TOUCH_M = 0.3;         //!< feet this close to the ground counts as touchdown when no landing was signalled (invented)
	static const float ROLL_S = 1.3;          //!< the roll (invented, PLF_ROLL_S)
	static const float MAX_DESCENT_MS = 18;   //!< no roll at this landing speed or faster (FIREFORCE JUMP_DEATH_MS)
	static const string WEIGHT_VAR = "Collective";
	static const string PROGRESS_VAR = "VehicleBrake";

	protected IEntity m_Man;
	protected CharacterAnimationComponent m_Anim;
	protected TAnimGraphVariable m_iWeight = -1;
	protected TAnimGraphVariable m_iProgress = -1;
	protected float m_fStart = -1;   //!< world time (s) of touchdown
	protected bool m_bSkip;

	//------------------------------------------------------------------------------------------------
	//! Can he roll? Alive, awake, and not landing fast enough to die.
	static bool CanRoll(IEntity man, float descent)
	{
		if (descent >= MAX_DESCENT_MS)
			return false;
		ChimeraCharacter ch = ChimeraCharacter.Cast(man);
		if (!ch)
			return false;
		CharacterControllerComponent cc = ch.GetCharacterController();
		return cc && cc.GetLifeState() == ECharacterLifeState.ALIVE;
	}

	//------------------------------------------------------------------------------------------------
	protected static float Now()
	{
		World w = GetGame().GetWorld();
		if (!w)
			return 0;
		return w.GetWorldTime() * 0.001;
	}

	//------------------------------------------------------------------------------------------------
	//! Touchdown: the roll starts now (once). descent in m/s.
	void Land(IEntity man, float descent)
	{
		if (m_fStart >= 0 || m_bSkip)
			return;
		if (!CanRoll(man, descent))
		{
			m_bSkip = true;
			Set(man, 0, 0);
			return;
		}
		m_fStart = Now();
	}

	//------------------------------------------------------------------------------------------------
	bool Rolling()
	{
		return m_fStart >= 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Every frame while he is seated under the canopy.
	void Update(IEntity man, float descent)
	{
		if (!man || m_bSkip)
			return;
		vector p = man.GetOrigin();
		float h = p[1] - GetGame().GetWorld().GetSurfaceY(p[0], p[2]);
		if (m_fStart < 0 && h <= TOUCH_M)
			Land(man, descent);
		if (m_bSkip)
			return;
		if (m_fStart >= 0)
		{
			Set(man, 1, Math.Clamp((Now() - m_fStart) / ROLL_S, 0, 1));
			return;
		}
		Set(man, Math.Clamp((PREP_FROM_M - h) / PREP_RAMP_M, 0, 1), 0);
	}

	//------------------------------------------------------------------------------------------------
	//! He is out of the seat (or the canopy is gone): weights off, and down to prone where he is owned, if he rolled.
	void Finish()
	{
		IEntity man = m_Man;
		if (!man)
			return;
		Set(man, 0, 0);
		if (m_fStart >= 0 && !m_bSkip)
			GetGame().GetCallqueue().CallLater(LieDown, 0, false, man);
		m_Man = null;
	}

	//------------------------------------------------------------------------------------------------
	protected static void LieDown(IEntity man)
	{
		ChimeraCharacter ch = ChimeraCharacter.Cast(man);
		if (!ch)
			return;
		RplComponent rpl = RplComponent.Cast(ch.FindComponent(RplComponent));
		if (rpl && !rpl.IsOwner())
			return;
		CharacterControllerComponent cc = ch.GetCharacterController();
		if (!cc || cc.GetLifeState() != ECharacterLifeState.ALIVE)
			return;
		CompartmentAccessComponent ca = ch.GetCompartmentAccessComponent();
		if (ca && ca.IsInCompartment())
			return;
		cc.SetStanceChange(ECharacterStanceChange.STANCECHANGE_TOPRONE);
	}

	//------------------------------------------------------------------------------------------------
	protected void Set(IEntity man, float weight, float progress)
	{
		if (man != m_Man)
		{
			m_Man = man;
			m_Anim = null;
			ChimeraCharacter ch = ChimeraCharacter.Cast(man);
			if (ch)
				m_Anim = ch.GetAnimationComponent();
			m_iWeight = -1;
			m_iProgress = -1;
			if (m_Anim)
			{
				m_iWeight = m_Anim.BindVariableFloat(WEIGHT_VAR);
				m_iProgress = m_Anim.BindVariableFloat(PROGRESS_VAR);
			}
			if (m_iWeight == -1 || m_iProgress == -1)
				Print("[Pronto] the character graph has no " + WEIGHT_VAR + "/" + PROGRESS_VAR + ": no landing fall.", LogLevel.WARNING);
		}
		if (!m_Anim)
			return;
		if (m_iWeight != -1)
			m_Anim.SetVariableFloat(m_iWeight, weight);
		if (m_iProgress != -1)
			m_Anim.SetVariableFloat(m_iProgress, progress);
	}

	//------------------------------------------------------------------------------------------------
	//! TEST read-back: the variable ids bound on the jumper (-1 = none).
	int TestWeightVar()
	{
		return m_iWeight;
	}

	int TestProgressVar()
	{
		return m_iProgress;
	}
}
