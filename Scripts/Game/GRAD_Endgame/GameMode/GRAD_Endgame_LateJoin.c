//------------------------------------------------------------------------------------------------
//! Join in progress. COALITION shows a late joiner no slotting menu once the match is live (the
//! "open slotting" prompt of its spectator menu only exists during safestart), so such a player
//! is stuck as a spectator. Until the phase named in the config begins (m_eLateJoinClosesAt,
//! default RADIO: open in phases 1 and 2) the slotting menu opens by itself once, and Shift+O
//! opens or closes it again. From then on a player without a slot only spectates.
//!
//! Client: GRAD_Endgame_FieldLogDisplay calls Update() and handles the key. The modded classes
//! below keep the key working on the spectator and slotting screens, and keep the pause menu's
//! Respawn from killing a spectator body. Server: the modded COA_SlottingManager refuses a new
//! slot claim once the window is closed.
class GRAD_Endgame_LateJoin
{
	protected static const float OFFER_DELAY = 3;   //!< seconds on the spectator screen first, so replicated slot data has arrived

	// Static because the HUD, which drives Update(), is made anew whenever the controlled entity
	// changes. The match is remembered by its game-mode component: a new match has a new one.
	protected static GRAD_Endgame_GameModeComponent s_OfferedIn;
	protected static GRAD_Endgame_GameModeComponent s_ClosedNoticeIn;
	protected static bool s_bMenuOpened;   //!< we opened the slotting menu: close it if the window closes
	protected static float s_fWaited;

	//------------------------------------------------------------------------------------------------
	//! Client: the local player controls COALITION's spectator body.
	static bool IsSpectating()
	{
		return COA_EntityHelper.IsSpectator(SCR_PlayerController.GetLocalControlledEntity());
	}

	//------------------------------------------------------------------------------------------------
	//! Client, every frame: offer the slotting menu once to a spectator without a slot, and after
	//! the window has closed tell him once that he stays a spectator.
	static void Update(float timeSlice)
	{
		GRAD_Endgame_GameModeComponent gameMode = GRAD_Endgame_GameModeComponent.GetInstance();
		if (!gameMode || !IsMatchLive() || !LocalPlayerIsSlotless())
		{
			s_fWaited = 0;
			s_bMenuOpened = false;
			return;
		}

		if (!IsOpen())
		{
			s_fWaited = 0;
			CloseWindow(gameMode);
			return;
		}

		if (s_OfferedIn == gameMode)
			return;

		// Only from the plain spectator screen: never over the pause, admin or Game Master menus.
		MenuBase top = GetGame().GetMenuManager().GetTopMenu();
		if (!IsSpectating() || !top || !top.IsInherited(COA_SpectatorMenu))
		{
			s_fWaited = 0;
			return;
		}

		s_fWaited += timeSlice;
		if (s_fWaited < OFFER_DELAY)
			return;

		OpenSlotting(gameMode);
	}

	//------------------------------------------------------------------------------------------------
	protected static void OpenSlotting(notnull GRAD_Endgame_GameModeComponent gameMode)
	{
		COA_PlayerMenuManager menus = GetMenuManager();
		if (!menus)
			return;

		s_OfferedIn = gameMode;
		s_bMenuOpened = true;
		menus.OpenSlottingMenu();
		GRAD_Endgame_ClientInfo.PushNotice("Join in progress", "No slot yet: choose one. [Shift+O] goes back to spectating and opens this again.", 12);
	}

	//------------------------------------------------------------------------------------------------
	//! The window is closed (phase 3): leave a slotting menu we opened, and say why once.
	protected static void CloseWindow(notnull GRAD_Endgame_GameModeComponent gameMode)
	{
		if (s_bMenuOpened)
		{
			s_bMenuOpened = false;
			MenuBase top = GetGame().GetMenuManager().GetTopMenu();
			COA_PlayerMenuManager menus = GetMenuManager();
			if (menus && top && top.IsInherited(COA_SlottingMenu))
				menus.OpenCurrentStateMenu();
		}

		GRAD_Endgame_Config cfg = GRAD_Endgame_ConfigLoader.Get();
		if (!cfg || !cfg.GetLateJoinSlotting() || gameMode.GetPhase() == GRAD_Endgame_EPhase.ENDED)
			return;

		if (s_ClosedNoticeIn == gameMode || !IsSpectating())
			return;

		s_ClosedNoticeIn = gameMode;
		NoticeSpectatorOnly();
	}

	//------------------------------------------------------------------------------------------------
	protected static void NoticeSpectatorOnly()
	{
		GRAD_Endgame_ClientInfo.PushNotice("Spectator only", "Late joining is closed. You cannot take a slot any more.", 10);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: a spectator confirmed the pause menu's Respawn (see the modded SCR_RespawnComponent).
	//! Without a slot he gets what he was after, the slotting menu, while the window is open.
	static void OnSpectatorRespawn()
	{
		GRAD_Endgame_GameModeComponent gameMode = GRAD_Endgame_GameModeComponent.GetInstance();
		if (!gameMode || !IsMatchLive())
			return;

		if (!LocalPlayerIsSlotless())
		{
			GRAD_Endgame_ClientInfo.PushNotice("Spectating", "Respawn is not available here. Use the spawn choice on the spectator screen when you are released.", 10);
			return;
		}

		if (IsOpen())
			OpenSlotting(gameMode);
		else
			NoticeSpectatorOnly();
	}

	//------------------------------------------------------------------------------------------------
	//! True while a slotless player may take a slot: the feature is on, the match is live and the
	//! phase has not reached the closing phase. False if the feature is off or the match is over.
	static bool IsOpen()
	{
		GRAD_Endgame_Config cfg = GRAD_Endgame_ConfigLoader.Get();
		GRAD_Endgame_GameModeComponent gameMode = GRAD_Endgame_GameModeComponent.GetInstance();
		if (!cfg || !gameMode || !cfg.GetLateJoinSlotting())
			return false;

		GRAD_Endgame_EPhase phase = gameMode.GetPhase();
		if (phase == GRAD_Endgame_EPhase.ENDED)
			return false;

		return phase < cfg.GetLateJoinClosesAt();
	}

	//------------------------------------------------------------------------------------------------
	//! True once COALITION's match is live (the state in which late joiners arrive).
	static bool IsMatchLive()
	{
		COA_Gamemode lobby = COA_Gamemode.GetInstance();
		return lobby && lobby.m_GamemodeState == COA_EGamemodeState.GAME;
	}

	//------------------------------------------------------------------------------------------------
	//! Client: this player is live in the match but holds no slot (a spectator who joined late).
	static bool LocalPlayerIsSlotless()
	{
		COA_SlottingManager slotting = COA_SlottingManager.GetInstance();
		if (!slotting)
			return false;

		int playerId = SCR_PlayerController.GetLocalPlayerId();
		return playerId > 0 && !slotting.IsPlayerInASlot(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the local player's menu manager (COALITION).
	protected static COA_PlayerMenuManager GetMenuManager()
	{
		PlayerController controller = GetGame().GetPlayerController();
		if (!controller)
			return null;
		return COA_PlayerMenuManager.Cast(controller.FindComponent(COA_PlayerMenuManager));
	}

	//------------------------------------------------------------------------------------------------
	//! Client: Shift+O. Open the slotting menu; pressed again while it is open, go back to spectating.
	static void Toggle()
	{
		GRAD_Endgame_GameModeComponent gameMode = GRAD_Endgame_GameModeComponent.GetInstance();
		if (!gameMode || !IsMatchLive() || !LocalPlayerIsSlotless())
			return;

		if (!IsOpen())
		{
			NoticeSpectatorOnly();
			return;
		}

		COA_PlayerMenuManager menus = GetMenuManager();
		if (!menus)
			return;

		MenuBase top = GetGame().GetMenuManager().GetTopMenu();
		if (top && top.IsInherited(COA_SlottingMenu))
		{
			s_bMenuOpened = false;
			menus.OpenCurrentStateMenu();   // back to the spectator screen
			return;
		}

		s_OfferedIn = gameMode;   // he found the menu: do not open it a second time by itself
		s_bMenuOpened = true;
		menus.OpenSlottingMenu();
	}
}

//------------------------------------------------------------------------------------------------
//! The pause menu's Respawn kills whatever the player controls (ForceDeath). For a spectator that
//! is COALITION's spectator body, whose physics are switched off; a client crashed in the physics
//! simulation right after such a kill (2026-11-29). A spectator body is never killed this way.
modded class SCR_RespawnComponent
{
	override void RequestPlayerSuicide()
	{
		if (!m_PlayerController || !COA_EntityHelper.IsSpectator(m_PlayerController.GetControlledEntity()))
		{
			super.RequestPlayerSuicide();
			return;
		}

		// A frame later: the pause menu closes itself after this call.
		if (m_PlayerController == GetGame().GetPlayerController())
			GetGame().GetCallqueue().CallLater(GRAD_Endgame_LateJoin.OnSpectatorRespawn, 100, false);
	}
}

//------------------------------------------------------------------------------------------------
//! Shift+O is bound for the character and the map; neither is active on these two screens, so they
//! activate a context of their own (Configs/System/chimeraInputCommon.conf).
modded class COA_SpectatorMenu
{
	override void OnMenuUpdate(float tDelta)
	{
		super.OnMenuUpdate(tDelta);
		GetGame().GetInputManager().ActivateContext("GRAD_Endgame_SpectatorContext");
	}
}

//------------------------------------------------------------------------------------------------
modded class COA_SlottingMenu
{
	override void OnMenuUpdate(float tDelta)
	{
		super.OnMenuUpdate(tDelta);
		GetGame().GetInputManager().ActivateContext("GRAD_Endgame_SpectatorContext");
	}
}

//------------------------------------------------------------------------------------------------
//! Server gate: a player who holds no slot may not claim one once the late-join window has closed.
//! Players who already hold a slot (reconnects restore theirs by another path), admins' kicks
//! (playerId 0) and the normal slotting phase before the match are not touched.
modded class COA_SlottingManager
{
	override void UpdateSlotPlayerID(int slotId, int playerId = -1)
	{
		if (Replication.IsServer() && playerId > 0 && GRAD_Endgame_LateJoin.IsMatchLive() && !IsPlayerInASlot(playerId))
		{
			GRAD_Endgame_Config cfg = GRAD_Endgame_ConfigLoader.Get();
			GRAD_Endgame_GameModeComponent gameMode = GRAD_Endgame_GameModeComponent.GetInstance();
			if (cfg && gameMode && cfg.GetLateJoinSlotting() && !GRAD_Endgame_LateJoin.IsOpen())
			{
				GRAD_Endgame_MatchLog.Write("late_join_refused", "", playerId, vector.Zero, "slot " + slotId.ToString() + ", the window closed");
				return;
			}
		}

		super.UpdateSlotPlayerID(slotId, playerId);
	}
}
