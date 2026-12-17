// ----------------------------------------------------------------------- //
//
// MODULE  : HUDSubtitles.cpp
//
// PURPOSE : Implementation of CHUDSubtitles to display subtitles
//
// (c) 2001 Monolith Productions, Inc.  All Rights Reserved
//
// ----------------------------------------------------------------------- //
#include "stdafx.h"
#include "HUDMgr.h"
#include "HUDSubtitles.h"
#include "PlayerMgr.h"
#include "InterfaceMgr.h"
#include "VarTrack.h"
#include <stdio.h>
#include <stdlib.h>

VarTrack g_vtAdjustedRadius;

void TestSubtitleFn(int argc, char **argv)
{

	if (argc <= 0) return;

	int nID = atoi(argv[0]);

	LTVector vPos;

	vPos.Init();

	g_pSubtitles->Show(nID,vPos);
	
}


CHUDSubtitles::CHUDSubtitles()
{
	m_UpdateFlags = kHUDFrame;
	m_eLevel = kHUDRenderText;
	m_bVisible = LTFALSE;
	m_fScale = 1.0f;
	m_fScaleY = 1.0f;
	m_bCinematicLayout = false;
	m_pText = LTNULL;
	m_bOverflow = LTFALSE;
	m_fElapsedTime = 0.0f;

	m_vSpeakerPos.Init();
	m_fRadius = 0.0;
	m_fDuration = -1.0f;
	m_bSubtitlePriority = false;
}
	

LTBOOL CHUDSubtitles::Init()
{
    g_pLTClient->RegisterConsoleProgram("TestSubtitle", TestSubtitleFn);


	UpdateLayout();
	if (!m_pText)
		return LTFALSE;

	return LTTRUE;

}
void CHUDSubtitles::Term()
{
	if (m_pText)
	{
		g_pFontManager->DestroyPolyString(m_pText);
		m_pText = LTNULL;
	}

}

void CHUDSubtitles::Render()
{
	// Sanity checks...
	if (!m_bVisible) return;
	if (GetConsoleInt("Subtitles",0) == 0) return;

	// Only show subtitles if conversations in range...
	LTVector vListenerPos;
	bool bListenerInClient;
	LTRotation rRot;
	g_pLTClient->GetListener(&bListenerInClient, &vListenerPos, &rRot);

	bool bForceDraw = (bool)(m_vSpeakerPos == LTVector(0, 0, 0));
	bForceDraw = g_pPlayerMgr->IsUsingExternalCamera() ? LTTRUE : bForceDraw;

	LTVector vPos = m_vSpeakerPos - vListenerPos;
	float fAdjustedRadius = m_fRadius * g_vtAdjustedRadius.GetFloat();

	if (!bForceDraw && vPos.Mag() > fAdjustedRadius)
		return;

	//render dropshadow
	float x,y;
	m_pText->GetPosition(&x,&y);
	m_pText->SetPosition(x+2.0f,y+2.0f);
	m_pText->SetColor(argbBlack);

	if (m_bOverflow)
		m_pText->RenderClipped(&m_DisplayRect);
	else
		m_pText->Render();

	//render normal
	m_pText->SetPosition(x,y);
	m_pText->SetColor(m_nTextColor);

	if (m_bOverflow)
		m_pText->RenderClipped(&m_DisplayRect);
	else
		m_pText->Render();


}

void CHUDSubtitles::Update()
{
	// Sanity checks...
	if (!m_bVisible) 
		return;

	if (GetConsoleInt("Subtitles",0) == 0) 
		return;


	//update the amount of time that has elapsed
	m_fElapsedTime += g_pLTClient->GetFrameTime();

	if (m_fEndTime < m_fElapsedTime)
	{
		Clear();
		return;
	}

	if (m_fScale != g_pInterfaceResMgr->GetXRatio() ||
        m_fScaleY != g_pInterfaceResMgr->GetYRatio() ||
        m_bCinematicLayout != (g_pPlayerMgr->IsUsingExternalCamera() != LTFALSE))
        SetScale(g_pInterfaceResMgr->GetXRatio());


	//scroll it
	if (!m_bOverflow) 
		return;

	if (m_fScrollStartTime < m_fElapsedTime)
	{
		LTFLOAT fElapsedTime = m_fElapsedTime - m_fScrollStartTime;
		m_fOffset = (fElapsedTime * m_fScrollSpeed);
		if (m_fOffset > m_fMaxOffset) m_fOffset = m_fMaxOffset;

		
		float textY = m_DisplayRect.y - m_fOffset;
		m_pText->SetPosition(m_DisplayRect.x,textY);

	}


}

LTBOOL CHUDSubtitles::Show(int nStringId, LTVector vSpeakerPos, LTFLOAT fRadius, LTFLOAT fDuration, bool bSubtitlePriority)
{

	if (!g_vtAdjustedRadius.IsInitted())
	{
        g_vtAdjustedRadius.Init(g_pLTClient, "SubtitleSoundRadiusPercent", LTNULL, 0.77f);
	}

	//if it's too far away, don't play it...
	LTVector vListenerPos;
	bool bListenerInClient;
	LTRotation rRot;
	g_pLTClient->GetListener(&bListenerInClient, &vListenerPos, &rRot);

	bool bForceDraw = (bool)(vSpeakerPos == LTVector(0, 0, 0));
	bForceDraw = g_pPlayerMgr->IsUsingExternalCamera() ? LTTRUE : bForceDraw;

	LTVector vPos = vSpeakerPos - vListenerPos;
	float fAdjustedRadius = fRadius * g_vtAdjustedRadius.GetFloat();
	float fDist = vPos.Mag();
	if (!bForceDraw && fDist > fAdjustedRadius)
	{
		return LTFALSE;
	}

	//should we override what ever is already playing?
	if (m_bVisible)
	{

		//if the old one has priority, and the new doesn't, don't play the new
		if (m_bSubtitlePriority && !bSubtitlePriority)
		{
			return LTFALSE;
		}

		//if they have the same priority, check distances
		if (m_bSubtitlePriority == bSubtitlePriority)
		{
			LTVector vOldPos = m_vSpeakerPos - vListenerPos;
			float fOldDist = vOldPos.Mag();

			
			if (fOldDist < fDist)
			{
				return LTFALSE;
			}
		}

	}
	

	ASSERT(m_pText);
	const char *pStr = LoadTempString(nStringId);
	
	
	if (!strlen(pStr))
	{
		g_pLTClient->CPrint("CHUDSubtitles::Show(%d) : No Text",nStringId);
		return LTFALSE;
	}
	
	
	
	
	m_pText->SetText(pStr);

	m_bVisible = LTTRUE;
	m_bSubtitlePriority = bSubtitlePriority;

	m_vSpeakerPos = vSpeakerPos;
	m_fRadius = fRadius;
	m_fDuration = fDuration;

	if (m_fDuration < 0.0f)
		m_fDuration = 0.04f * (float)m_pText->GetLength();


	// SetScale owns the complete layout, including the first display of a
	// subtitle. Do not overwrite its corrected vertical position here.
	m_fEndTime = m_fDuration;
	m_fElapsedTime = 0.0f;
	SetScale(g_pInterfaceResMgr->GetXRatio());

	return LTTRUE;

}

void CHUDSubtitles::Clear()
{
	m_bVisible = LTFALSE;
	if (m_pText)
		m_pText->SetText(" ");

	//reset our elapsed time as well, just to be safe
	m_fElapsedTime = 0.0f;

	m_bSubtitlePriority = false;

}



void CHUDSubtitles::SetScale(float fScale)
{
    // Layout.txt uses a 640x480 reference space. On widescreen, positions
    // and wrapping scale on their own axes while glyph height uses the
    // smaller ratio, preserving the original 4:3 text proportions.
    m_fScale = fScale;
    m_fScaleY = g_pInterfaceResMgr->GetYRatio();
    m_bCinematicLayout = (g_pPlayerMgr->IsUsingExternalCamera() != LTFALSE);

    float fFontSize = g_pInterfaceResMgr->GetFontRatio() * (float)m_nBaseFontSize;
    if (fFontSize < 1.0f) fFontSize = 1.0f;
    if (fFontSize > 255.0f) fFontSize = 255.0f;
    m_nFontSize = (uint8)fFontSize;
    if (!m_pText)
        return;

    const LTIntPt pos = m_bCinematicLayout ? m_CinematicPos : m_FullScreenPos;
    const uint16 width = m_bCinematicLayout ? m_nCinematicWidth : m_nFullScreenWidth;
    m_DisplayRect.x = (float)pos.x * m_fScale;
    m_DisplayRect.y = (float)pos.y * m_fScaleY;
    m_DisplayRect.width = (float)width * m_fScale;
    m_DisplayRect.height = 2.0f + (float)m_nMaxLines * (float)m_nFontSize;

    // Keep the text block on-screen even when the authored cinema box is
    // close to an edge. Leave its authored position alone when it fits.
    const float screenW = (float)g_pInterfaceResMgr->GetScreenWidth();
    const float screenH = (float)g_pInterfaceResMgr->GetScreenHeight();
    if (screenW > 0.0f)
    {
        if (m_DisplayRect.width > screenW) m_DisplayRect.width = screenW;
        if (m_DisplayRect.x + m_DisplayRect.width > screenW)
            m_DisplayRect.x = screenW - m_DisplayRect.width;
    }
    if (screenH > 0.0f)
    {
        if (m_DisplayRect.height > screenH) m_DisplayRect.height = screenH;
        if (m_DisplayRect.y + m_DisplayRect.height > screenH)
            m_DisplayRect.y = screenH - m_DisplayRect.height;
    }
    if (m_DisplayRect.x < 0.0f) m_DisplayRect.x = 0.0f;
    if (m_DisplayRect.y < 0.0f) m_DisplayRect.y = 0.0f;

    m_pText->SetCharScreenHeight(m_nFontSize);
    m_pText->SetWrapWidth((uint16)m_DisplayRect.width);

    float fw = 0.0f, fh = 0.0f;
    m_pText->GetDims(&fw, &fh);
    const uint32 numLines = (uint32)(fh / (float)m_nFontSize);
    float textX = m_DisplayRect.x;
    float textY = m_DisplayRect.y;

    if (numLines > m_nMaxLines || fh > m_DisplayRect.height)
    {
        m_bOverflow = LTTRUE;
        const float duration = m_fDuration > 0.001f ? m_fDuration : 0.001f;
        const float fTimePerLine = duration / ((float)numLines + 1.0f);
        m_fScrollStartTime = (float)m_nMaxLines * fTimePerLine;
        m_fScrollSpeed = (float)m_nFontSize / fTimePerLine;
        m_fMaxOffset = fh + 2.0f - m_DisplayRect.height;
        if (m_fMaxOffset < 0.0f) m_fMaxOffset = 0.0f;
        m_fOffset = (m_fElapsedTime - m_fScrollStartTime) * m_fScrollSpeed;
        if (m_fOffset < 0.0f) m_fOffset = 0.0f;
        if (m_fOffset > m_fMaxOffset) m_fOffset = m_fMaxOffset;
        textY -= m_fOffset;
    }
    else
    {
        m_bOverflow = LTFALSE;
        textX += (m_DisplayRect.width - fw) / 2.0f;
        m_fOffset = m_DisplayRect.height - fh;
        textY += m_fOffset;
        m_fScrollSpeed = 0.0f;
    }

    m_pText->SetPosition(textX, textY);
    if (getenv("LT_TRACE_SUBTITLES"))
        fprintf(stderr, "[subtitles] screen=%ux%u scale=%.3f,%.3f font=%u cinema=%d rect=(%.1f,%.1f %.1fx%.1f) text=(%.1f,%.1f) overflow=%d\n",
                g_pInterfaceResMgr->GetScreenWidth(), g_pInterfaceResMgr->GetScreenHeight(),
                m_fScale, m_fScaleY, (unsigned)m_nFontSize, (int)m_bCinematicLayout,
                m_DisplayRect.x, m_DisplayRect.y, m_DisplayRect.width, m_DisplayRect.height,
                textX, textY, (int)m_bOverflow);
}


void CHUDSubtitles::UpdateLayout()
{

	char *pTag = "Subtitle";

	m_CinematicPos = g_pLayoutMgr->GetPoint(pTag,"Pos");
	m_nCinematicWidth = (uint16)g_pLayoutMgr->GetInt(pTag,"Width");
	m_FullScreenPos = g_pLayoutMgr->GetPoint(pTag,"FullScreenPos");
	m_nFullScreenWidth = (uint16)g_pLayoutMgr->GetInt(pTag,"FullScreenWidth");
	m_nMaxLines  = (uint8)g_pLayoutMgr->GetInt(pTag,"NumLines");


	uint8 nFont = (uint8)g_pLayoutMgr->GetInt(pTag,"Font");
	m_pFont = g_pInterfaceResMgr->GetFont(nFont);
	m_nFontSize = m_nBaseFontSize = (uint8)g_pLayoutMgr->GetInt(pTag,"FontSize");

	m_pText = g_pFontManager->CreateFormattedPolyString(m_pFont," ",(float)m_BasePos.x,(float)m_BasePos.y);
	if (!m_pText)
		return;

	LTVector vCol = g_pLayoutMgr->GetVector(pTag,"TextColor");
	uint8 nR = (uint8)vCol.x;
	uint8 nG = (uint8)vCol.y;
	uint8 nB = (uint8)vCol.z;
	m_nTextColor = SET_ARGB(0xFF,nR,nG,nB);

	m_pText->SetColor(m_nTextColor);
	

}



