// ----------------------------------------------------------------------- //
//
// MODULE  : HUDPopup.cpp
//
// PURPOSE : Implementation of CHUDPopup to display popups
//
// (c) 2001 Monolith Productions, Inc.  All Rights Reserved
//
// ----------------------------------------------------------------------- //

//
// Includes...
//

	#include "stdafx.h"
	#include "HUDMgr.h"
	#include "InterfaceResMgr.h"
	#include "PopupMgr.h"
	#include "HUDPopup.h"



// ----------------------------------------------------------------------- //
//
//  ROUTINE:	CHUDPopup::CHUDPopup
//
//  PURPOSE:	Constructor
//
// ----------------------------------------------------------------------- //

CHUDPopup::CHUDPopup()
:	CHUDItem		( )
{
	m_UpdateFlags	= kHUDFrame;
	m_fLayoutX = m_fLayoutY = -1.0f;
	m_bVisible		= LTFALSE;	
	m_bColorOverride = LTFALSE;
}


// ----------------------------------------------------------------------- //
//
//  ROUTINE:	CHUDPopup::Init
//
//  PURPOSE:	Initialize the popup...
//
// ----------------------------------------------------------------------- //

LTBOOL CHUDPopup::Init()
{
	m_Text.Create(" ",0,0,g_pInterfaceResMgr->GetFont(0),8,LTNULL);
	m_Frame.Create(g_pInterfaceResMgr->GetTexture("interface\\menu\\sprtex\\frame.dtx"),200,320,LTTRUE);

	return LTTRUE;

}

// ----------------------------------------------------------------------- //
//
//  ROUTINE:	CHUDPopup::Term
//
//  PURPOSE:	Destroy thyself...
//
// ----------------------------------------------------------------------- //

void CHUDPopup::Term()
{
	m_Frame.Destroy();
	m_Text.Destroy();
}


// ----------------------------------------------------------------------- //
//
//  ROUTINE:	CHUDPopup::Hide
//
//  PURPOSE:	NONE
//
// ----------------------------------------------------------------------- //

void CHUDPopup::Hide( )
{
	m_bVisible = LTFALSE;
}

// ----------------------------------------------------------------------- //
//
//  ROUTINE:	CHUDPopup::Render
//
//  PURPOSE:	Draw the popup...
//
// ----------------------------------------------------------------------- //

void CHUDPopup::Render()
{
	if (!m_bVisible) return;
	if (m_fLayoutX != g_pInterfaceResMgr->GetXRatio() ||
		m_fLayoutY != g_pInterfaceResMgr->GetYRatio())
		RelayoutDocument();
	m_Frame.Render();
	m_Text.Render();
}


// ----------------------------------------------------------------------- //
//
//  ROUTINE:	CHUDPopup::Update
//
//  PURPOSE:	Update the popup...
//
// ----------------------------------------------------------------------- //

void CHUDPopup::Update()
{
	// Sanity checks...
	if( !IsVisible() ) return;

	if (m_fLayoutX != g_pInterfaceResMgr->GetXRatio() ||
		m_fLayoutY != g_pInterfaceResMgr->GetYRatio())
		RelayoutDocument();

}


// ----------------------------------------------------------------------- //
//
//  ROUTINE:	CHUDPopup::SetScale
//
//  PURPOSE:	Set the items scale...
//
// ----------------------------------------------------------------------- //

void CHUDPopup::SetScale(float fScale)
{
	m_Frame.SetScale( fScale );
	m_Text.SetScale( fScale );

	m_fScale = fScale;
}


// ----------------------------------------------------------------------- //
//
//  ROUTINE:	CHUDPopup::Show
//
//  PURPOSE:	Display the popup with the passed in text...
//
// ----------------------------------------------------------------------- //

void CHUDPopup::Show( uint8 nPopupID, const char *pText )
{
	POPUP* pPopup = g_pPopupMgr->GetPopup(nPopupID);
	if (!pPopup) return;

	CUIFont *pFont = g_pInterfaceResMgr->GetFont(pPopup->nFont);
	m_DocumentSize = pPopup->sSize;
	m_DocumentTextOffset = pPopup->sTextOffset;

	m_Frame.SetFrame(g_pInterfaceResMgr->GetTexture(pPopup->szFrame));
	m_Frame.SetSize(pPopup->sSize.x,pPopup->sSize.y);

	m_Text.SetScale(1.0f);

	m_Text.SetString( (pText ? pText : "") );

	m_Text.SetFont(pFont,pPopup->nFontSize);

	if( !m_bColorOverride )
		m_Text.SetColors(pPopup->argbTextColor,pPopup->argbTextColor,pPopup->argbTextColor);

	m_bColorOverride = LTFALSE;
	
	m_Text.SetFixedWidth(pPopup->nTextWidth);
	RelayoutDocument();

	m_bVisible = LTTRUE;
}

// A document is a single composition, not an edge-anchored HUD widget.
void CHUDPopup::RelayoutDocument()
{
	const float xRatio = g_pInterfaceResMgr->GetXRatio();
	const float yRatio = g_pInterfaceResMgr->GetYRatio();
	float scale = xRatio < yRatio ? xRatio : yRatio;
	if (scale <= 0.0f)
		return;

	// CLTGUI controls scale their base position as well as their size.
	LTIntPt pos((int)((640.0f * xRatio / scale - m_DocumentSize.x) * 0.5f),
		(int)((480.0f * yRatio / scale - m_DocumentSize.y) * 0.5f));

	m_Frame.SetBasePos(pos);
	pos.x += m_DocumentTextOffset.x;
	pos.y += m_DocumentTextOffset.y;
	m_Text.SetBasePos(pos);
	SetScale(scale);
	m_fLayoutX = xRatio;
	m_fLayoutY = yRatio;
}
