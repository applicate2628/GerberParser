#pragma once

#include "InputStream.h"

class CGerberParser;
class CGerberState;
class CGerberRender;
class CPart;
class CRectangle;
class CLayer;

struct GerberCoordinates {
    unsigned int operation = 0;
    double x = 0, y = 0;
};

class CGerberCommand
{
protected:
	CGerberState* m_pState;
public:
	CGerberCommand();
	CGerberCommand(CGerberState* pState);
	virtual ~CGerberCommand();
	static CGerberCommand* Create(CGerberParser* pParser, CGerberState* pState, GerberCoordinates* coordinates = nullptr);
	virtual void Render(CGerberRender* pRender, double dDeflate);
	virtual void Inflate(CPart* pPart);
	virtual void Inflate(CRectangle* pRect);
	bool MatchesLayer(CLayer* pLayer);
};

