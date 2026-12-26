#pragma once

struct BdStreamSocket
{
	int handle;
};

extern "C" BdStreamSocket *BdStreamSocketConstruct(BdStreamSocket *);
