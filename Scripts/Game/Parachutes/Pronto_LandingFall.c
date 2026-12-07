//------------------------------------------------------------------------------------------------
//! Parachute landing fall (FIREFORCE, Charles 2026-12-07: "Prep + roll"). One per jumper under a canopy, on every machine.
//!
//! From PREP_FROM_M above the ground he takes the prep (feet and knees together, knees a little bent, chin tucked, hands on the
//! risers): the graph's PLF pose blends in by Collective over PREP_RAMP_M. At touchdown the roll plays over ROLL_S (balls of
//! the feet, calf, thigh, hip, back, onto his right side): VehicleBrake runs 0..1 and picks the PLF clip's frames (Parachute.agf,
//! ChutePlfPose). The deployed canopy holds the get-out for ROLL_S meanwhile (Pronto_ParachuteDeployedEntity.m_fLandingHoldS).
//! Once he is out of the seat he is put straight into prone on the machine that owns him (ForceStance: no stand-to-prone), and
//! the weights stay up until the parachute graph has faded out (CLEAR_AFTER_MS): dropped at once, the fade showed the hang mixed
//! with the lying pose, legs flung up (Workbench 2026-12-07). He ends down and gets up from there. No roll at MAX_DESCENT_MS or faster (that landing kills), or if he is dead or unconscious: Pronto's get-out as before.
//! Variables: an injected graph can only read ones vanilla player_main.agr has, so the PLF uses two only other vehicles set:
//! Collective (helicopters) and VehicleBrake (cars). Parachute.agr declares Collective, as it does CrankX/CrankY for the kicks.
//! The clip is made by FIREFORCE's tools/chute-probe/twist/plfgen.py from Pronto's hang clip.
//! His rifle stays slung on his back from the door to the ground (Charles 2026-12-07): seated under the canopy the game keeps
//! the weapon in his hands, and with his hands up on the risers it floated in front of him; drawn at the get-out, it flung his
//! arm up. Sling() puts it away on the machine that owns him, every frame he is seated and until he is lying prone.
//------------------------------------------------------------------------------------------------
class Pronto_LandingFall : Managed
{
	static const float PREP_FROM_M = 30;      //!< prep starts this high (invented, FIREFORCE docs/balance.md PLF_PREP_FROM_M)
	static const float PREP_RAMP_M = 5;       //!< and is fully in this much lower (invented)
	static const float TOUCH_M = 0.3;         //!< feet this close to the ground counts as touchdown when no landing was signalled (invented)
	static const float ROLL_S = 2.0;          //!< the roll and on to prone (invented, PLF_ROLL_S): the clip's last third turns him face down
	static const float STIFF_S = 0.9;         //!< no PLF taken: the same clip, faster, no prep: he falls over (invented, PLF_STIFF_S)
	static const float STIFF_BLEND_S = 0.15;  //!< and the pose comes in this fast at touchdown (invented)
	static const string PLF_ACTION = "CharacterStandCrouchToggle";   //!< vanilla crouch (X / pad B): takes the landing position
	static const float MAX_DESCENT_MS = 18;   //!< no roll at this landing speed or faster (FIREFORCE JUMP_DEATH_MS)
	static const float PRONE_AT = 0.7;        //!< roll progress at which he is set prone, still seated (invented)
	static const int CLEAR_AFTER_MS = 1000;   //!< the weights go to 0 this long after he leaves the seat (invented: past the graph's fade)
	static const string WEIGHT_VAR = "Collective";
	static const string PROGRESS_VAR = "VehicleBrake";

	protected IEntity m_Man;
	protected CharacterAnimationComponent m_Anim;
	protected TAnimGraphVariable m_iWeight = -1;
	protected TAnimGraphVariable m_iProgress = -1;
	protected float m_fStart = -1;   //!< world time (s) of touchdown
	protected bool m_bSkip;
	protected bool m_bProneAsked;
	protected bool m_bTaken;         //!< the landing position was taken (the jumper pressed crouch; AI always)
	protected bool m_bStiff;         //!< touched down without it
	protected bool m_bHinted;
	protected bool m_bListening;
	protected Pronto_ParachuteDeployedEntity m_Canopy;   //!< tells the server when he takes it (null in a test)

	void Pronto_LandingFall(Pronto_ParachuteDeployedEntity canopy = null)
	{
		m_Canopy = canopy;
	}

	void ~Pronto_LandingFall()
	{
		StopListening();
	}

	//! Every machine: the landing position is taken (from the server's broadcast, or here on the owner).
	void SetTaken()
	{
		m_bTaken = true;
	}

	bool Taken()
	{
		return m_bTaken;
	}

	//! A player's own machine: true; AI (no player controls him): false, and he always takes it.
	protected static bool IsPlayer(IEntity man)
	{
		return GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(man) != 0;
	}

	protected void OnPlfKey(float value = 0, EActionTrigger reason = 0)
	{
		if (m_bTaken || m_fStart >= 0)
			return;
		m_bTaken = true;
		StopListening();
		SCR_HintManagerComponent.ShowCustomHint("Feet and knees together.", "Landing", 2);
		if (m_Canopy)
			m_Canopy.AskPlfTaken();
	}

	protected void StopListening()
	{
		if (!m_bListening)
			return;
		m_bListening = false;
		InputManager input = GetGame().GetInputManager();
		if (input)
			input.RemoveActionListener(PLF_ACTION, EActionTrigger.DOWN, OnPlfKey);
	}

	//! Owner, from PREP_FROM_M: the hint, and the key; AI takes it at once.
	protected void AskForIt(IEntity man)
	{
		if (m_bTaken || m_bHinted)
			return;
		ChimeraCharacter ch = ChimeraCharacter.Cast(man);
		if (!ch || !Owns(ch))
			return;
		m_bHinted = true;
		if (!IsPlayer(man))
		{
			m_bTaken = true;   // AI jumpers always take it (the server decides the same)
			return;
		}
		InputManager input = GetGame().GetInputManager();
		if (input)
		{
			input.AddActionListener(PLF_ACTION, EActionTrigger.DOWN, OnPlfKey);
			m_bListening = true;
		}
		SCR_HintManagerComponent.ShowCustomHint("Take the landing position: <action name=\"" + PLF_ACTION + "\"/> before you touch down. Land without it and you land stiff.", "Landing", 8);
	}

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
		StopListening();
		m_bStiff = !m_bTaken;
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
			float el = Now() - m_fStart;
			if (m_bStiff)
				Set(man, Math.Clamp(el / STIFF_BLEND_S, 0, 1), Math.Clamp(el / STIFF_S, 0, 1));
			else
				Set(man, 1, Math.Clamp(el / ROLL_S, 0, 1));
			float k = Math.Clamp(el / HoldS(m_bTaken), 0, 1);
			// still seated, near the end of the roll: prone already, so when the parachute graph lets go the character's own pose is
			// lying too (standing, the blend out flung his legs up: Workbench 2026-12-07)
			if (k >= PRONE_AT && !m_bProneAsked)
			{
				m_bProneAsked = true;
				Prone(man);
			}
			return;
		}
		if (h <= PREP_FROM_M)
			AskForIt(man);
		if (!m_bTaken)
		{
			Set(man, 0, 0);
			return;
		}
		Set(man, Math.Clamp((PREP_FROM_M - h) / PREP_RAMP_M, 0, 1), 0);
	}

	//! How long the canopy holds the get-out: the roll, or the stiff fall.
	static float HoldS(bool taken)
	{
		if (taken)
			return ROLL_S;
		return STIFF_S;
	}

	//------------------------------------------------------------------------------------------------
	//! He is out of the seat (or the canopy is gone): if he rolled, straight to prone where he is owned, and the weights off once the
	//! parachute graph has faded out; if not, the weights off now.
	void Finish()
	{
		StopListening();
		IEntity man = m_Man;
		if (!man)
			return;
		if (m_fStart >= 0 && !m_bSkip)
		{
			LieDown(man, 0);
			GetGame().GetCallqueue().CallLater(Clear, CLEAR_AFTER_MS, false, man);
		}
		else
		{
			Set(man, 0, 0);
		}
		m_Man = null;
	}

	//------------------------------------------------------------------------------------------------
	protected static void Clear(IEntity man)
	{
		ChimeraCharacter ch = ChimeraCharacter.Cast(man);
		if (!ch)
			return;
		CompartmentAccessComponent ca = ch.GetCompartmentAccessComponent();
		if (ca && ca.IsInCompartment())
			return;   // in a vehicle already: it sets these itself
		Sling(ch);
		CharacterAnimationComponent ac = ch.GetAnimationComponent();
		if (!ac)
			return;
		TAnimGraphVariable w = ac.BindVariableFloat(WEIGHT_VAR);
		TAnimGraphVariable p = ac.BindVariableFloat(PROGRESS_VAR);
		if (w != -1)
			ac.SetVariableFloat(w, 0);
		if (p != -1)
			ac.SetVariableFloat(p, 0);
	}

	//------------------------------------------------------------------------------------------------
	//! Out of the seat: prone, on the machine that owns him. The get-out takes a few frames, so it waits for it (every LIE_POLL_MS, up
	//! to LIE_TRIES), then forces prone; if that has not taken, the stance change.
	static const int LIE_POLL_MS = 50;
	static const int LIE_TRIES = 60;
	protected static void LieDown(IEntity man, int tries)
	{
		ChimeraCharacter ch = ChimeraCharacter.Cast(man);
		if (!ch || !Owns(ch))
			return;
		Sling(ch);
		CompartmentAccessComponent ca = ch.GetCompartmentAccessComponent();
		if (ca && (ca.IsInCompartment() || ca.IsGettingOut()) && tries < LIE_TRIES)
		{
			GetGame().GetCallqueue().CallLater(LieDown, LIE_POLL_MS, false, man, tries + 1);
			return;
		}
		Prone(ch);
		CharacterControllerComponent cc = ch.GetCharacterController();
		if (cc && cc.GetStance() != ECharacterStance.PRONE && tries < LIE_TRIES)
		{
			cc.SetStanceChange(ECharacterStanceChange.STANCECHANGE_TOPRONE);
			GetGame().GetCallqueue().CallLater(LieDown, LIE_POLL_MS, false, man, tries + 1);
		}
	}

	protected static bool Owns(ChimeraCharacter ch)
	{
		RplComponent rpl = RplComponent.Cast(ch.FindComponent(RplComponent));
		return !rpl || rpl.IsOwner();
	}

	//! Rifle (or whatever is in his hands) put away, on the machine that owns him, alive only.
	static void Sling(IEntity man)
	{
		ChimeraCharacter ch = ChimeraCharacter.Cast(man);
		if (!ch || !Owns(ch))
			return;
		CharacterControllerComponent cc = ch.GetCharacterController();
		if (!cc || cc.GetLifeState() != ECharacterLifeState.ALIVE)
			return;
		BaseWeaponManagerComponent wm = cc.GetWeaponManagerComponent();
		if (wm && wm.GetCurrentWeapon())
			cc.SelectWeapon(null);
	}

	//! Forced prone, alive and owned only.
	protected static void Prone(IEntity man)
	{
		ChimeraCharacter ch = ChimeraCharacter.Cast(man);
		if (!ch || !Owns(ch))
			return;
		CharacterControllerComponent cc = ch.GetCharacterController();
		if (!cc || cc.GetLifeState() != ECharacterLifeState.ALIVE)
			return;
		if (cc.GetStance() != ECharacterStance.PRONE)
			cc.ForceStance(ECharacterStance.PRONE);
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
