// enhanced/demonware/bd_http_request.cpp: bdHTTPRequest::start (Store MP 140872220, ZM 14086FD10) for the enhanced
// build. The original makes the request's WinHTTP response object and hands it to the WinHTTP worker, which asks
// XNetworking for the URL's security information before it opens the request; with no GDK networking every request
// fails there. The local service's fileshare URLs are answered here instead, in process, as the auth reply is
// (bd_http_auth.cpp): the response is made the same way and completed at once; a film being streamed is taken by a thread of the service's. Every other request completes with
// the result BdBeginWinHttpRequest gives in this build: it can't connect.
#ifdef T6_STORE
#include "demonware/bd_reference.h"
#include "enhanced/local_demonware.h"

extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" BdReferencable *BdConstructWinHttpResponse(void *, void *);
extern "C" void BdCompleteWinHttpRequest(void *, unsigned);

extern "C" BdReferencable **BdStartHttpRequest(void *request, BdReferencable **response, int)
{
	*response = nullptr;
	void *storage = BdAllocate(0xa0e8);
	if (!storage)
		return response;
	BdReferencable *made = BdConstructWinHttpResponse(storage, request);
	++made->count;  // the caller's reference
	*response = made;
	++made->count;  // the stream's own
	if (LocalDemonware_StreamUpload(made, BdCompleteWinHttpRequest))
		return response;
	--made->count;
	BdCompleteWinHttpRequest(made, LocalDemonware_AnswerHttp(made) ? 0 : 0x80072efdu);  // ERROR_WINHTTP_CANNOT_CONNECT
	return response;
}
#endif
