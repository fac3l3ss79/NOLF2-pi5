// ----------------------------------------------------------------------- //
//
// MODULE  : HUDMissionText.cpp
//
// PURPOSE : Implementation of CHUDMissionText to display messages
//
// (c) 2001 Monolith Productions, Inc.  All Rights Reserved
//
// ----------------------------------------------------------------------- //
#include "stdafx.h"
#include "HUDMgr.h"
#include "HUDMissionText.h"
#include "InterfaceResMgr.h"
#include "LayoutMgr.h"
#include "ClientUtilities.h"
#include <stdio.h>
#include <stdlib.h>

CHUDMissionText::CHUDMissionText()
{
	m_UpdateFlags = kHUDFrame;
	m_eLevel = kHUDRenderText;
	m_bVisible = LTFALSE;
	m_bPause = LTFALSE;
	m_fScale = 1.0f;
	m_fScaleY = 1.0f;
	m_pText = LTNULL;
}
	

LTBOOL CHUDMissionText::Init()
{
	UpdateLayout();
	if (!m_pText)
		return LTFALSE;

	return LTTRUE;

}
void CHUDMissionText::Term()
{
	m_Text.Clear();
	if (m_pText)
	{
		g_pFontManager->DestroyPolyString(m_pText);
		m_pText = LTNULL;
	}

}

void CHUDMissionText::Render()
{
	if (!m_bVisible) return;
	m_Text.Render();
}

void CHUDMissionText::Update()
{
	// Sanity checks...
	if (!IsVisible() || m_bPause) return;

	if (m_fScale != g_pInterfaceResMgr->GetXRatio() ||
		m_fScaleY != g_pInterfaceResMgr->GetYRatio())
	{
		const bool bActive = m_Text.IsActive();
		SetScale(g_pInterfaceResMgr->GetXRatio());
		// TimedText caches the position and glyph geometry in Init().
		// Restart only an active caption after a resolution change so it
		// cannot render at its old, possibly off-screen position.
		if (bActive)
		{
			m_Text.Init(m_Format);
			m_Text.Start();
			m_Text.Show();
		}
	}

	m_Text.Update();

}

void CHUDMissionText::Start(int nMessageID)
{
	Start(LoadTempString(nMessageID));
}

void CHUDMissionText::Start(char *pszString)
{

	ASSERT(m_pText);
	m_pText->SetText(pszString);
	m_bVisible = LTTRUE;
	m_bPause = LTFALSE;

	SetScale(g_pInterfaceResMgr->GetXRatio());

	// Set up the timed text and start it off
	m_Text.Init( m_Format );
	m_Text.Start();
	m_Text.Show();
	

}

void CHUDMissionText::Clear()
{
	m_bVisible = LTFALSE;
	m_Text.Clear();
}

void CHUDMissionText::Pause(LTBOOL bPause)
{
	m_bPause = bPause;
	if (bPause)
		m_Text.Pause();
	else
		m_Text.Resume();
}

void CHUDMissionText::SetScale(float fScale)
{
	if (!m_pText)
		return;

	m_fScale = fScale;
	m_fScaleY = g_pInterfaceResMgr->GetYRatio();

	// Mission captions are authored in a 640x480 reference space.
	// Use horizontal scale for x/wrap width, vertical scale for y,
	// and the smaller ratio for glyph height (upstream widescreen fix).
	float fFontSize = g_pInterfaceResMgr->GetFontRatio() * (float)m_nBaseFontSize;
	if (fFontSize < 1.0f) fFontSize = 1.0f;
	if (fFontSize > 255.0f) fFontSize = 255.0f;
	m_nFontSize = (uint8)fFontSize;

	const float x = m_fScale * (float)m_BasePos.x;
	float y = m_fScaleY * (float)m_BasePos.y;
	float fWidth = m_fScale * (float)m_nWidth;
	const float screenW = (float)g_pInterfaceResMgr->GetScreenWidth();
	const float screenH = (float)g_pInterfaceResMgr->GetScreenHeight();
	if (screenW > x && fWidth > screenW - x)
		fWidth = screenW - x;
	if (fWidth > 65535.0f) fWidth = 65535.0f;
	if (fWidth < 1.0f && m_nWidth) fWidth = 1.0f;

	m_pText->SetCharScreenHeight(m_nFontSize);
	m_pText->SetWrapWidth((uint16)fWidth);

	// Reserve space for the actual formatted text, including its second
	// line, with a 16-reference-pixel bottom margin and the drop shadow.
	// Keep the original position when it already fits.
	const float textH = m_pText->GetHeight();
	if (screenH > 0.0f)
	{
		const float maxY = screenH - 16.0f * m_fScaleY - 2.0f - textH;
		if (y > maxY) y = maxY;
	}
	if (y < 0.0f) y = 0.0f;
	m_pText->SetPosition(x,y);

	if (m_bVisible && getenv("LT_TRACE_MISSIONTEXT"))
	{
		fprintf(stderr, "[missiontext] screen=%ux%u scale=%.3f,%.3f font=%u pos=%.1f,%.1f textHeight=%.1f bottom=%.1f wrap=%u\n",
			g_pInterfaceResMgr->GetScreenWidth(), g_pInterfaceResMgr->GetScreenHeight(),
			m_fScale, m_fScaleY, (unsigned)m_nFontSize, x, y,
			textH, y + textH + 2.0f, (unsigned)(uint16)fWidth);
	}
}

void CHUDMissionText::UpdateLayout()
{

	char *pTag = "MissionText";
	m_BasePos = g_pLayoutMgr->GetPoint(pTag,"Pos");

	uint8 nFont = (uint8)g_pLayoutMgr->GetInt(pTag,"Font");
	m_pFont = g_pInterfaceResMgr->GetFont(nFont);
	m_nFontSize = m_nBaseFontSize = (uint8)g_pLayoutMgr->GetInt(pTag,"FontSize");

	m_fScale = g_pInterfaceResMgr->GetXRatio();
	m_fScaleY = g_pInterfaceResMgr->GetYRatio();
	float x = m_fScale * (float)m_BasePos.x;
	float y = m_fScaleY * (float)m_BasePos.y;
	m_pText = g_pFontManager->CreateFormattedPolyString(m_pFont," ",x,y);
	if (!m_pText)
		return;

	m_nWidth = (uint16)g_pLayoutMgr->GetInt(pTag,"Width");
	SetScale(g_pInterfaceResMgr->GetXRatio());

	m_Format.text = m_pText;

	LTVector vCol = g_pLayoutMgr->GetVector(pTag,"TextColor");
	uint8 nR = (uint8)vCol.x;
	uint8 nG = (uint8)vCol.y;
	uint8 nB = (uint8)vCol.z;
	m_Format.color = SET_ARGB(0xFF,nR,nG,nB);
	
	m_Format.useDroppedShadow = LTTRUE;

	m_Format.numberOfLinesBeforeScroll = g_pLayoutMgr->GetInt(pTag,"NumLines");
	m_Format.clipRect = NULL;
	m_Format.initialDelay = 0.0f;
	m_Format.characterDelay = g_pLayoutMgr->GetFloat(pTag,"LetterDelay");
	m_Format.lineDelay = g_pLayoutMgr->GetFloat(pTag,"LineDelay");
	m_Format.scrollTime  = g_pLayoutMgr->GetFloat(pTag,"LineScrollTime");
	m_Format.completeDelay = g_pLayoutMgr->GetFloat(pTag,"FadeDelay");
	m_Format.fadeTime = g_pLayoutMgr->GetFloat(pTag,"FadeTime");

	g_pLayoutMgr->GetString(pTag,"TypeSound",m_Format.textDisplaySound, TIMED_TEXT_SOUND_NAME_LENGTH );
	g_pLayoutMgr->GetString(pTag,"ScrollSound",m_Format.scrollSound, TIMED_TEXT_SOUND_NAME_LENGTH );

}
