/**
 * Copyright (c) 2017-2022 Paul-Louis Ageneau
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "websocket.hpp"

#include <emscripten/emscripten.h>

#include <iostream>

static void ensureWsInit();

static int wsCreateWebSocket(const char *pUrl) {
	ensureWsInit();

	return EM_ASM_INT({
        const ctx = globalThis.__dc_ws;
        const url = ctx.readUTF8($0);

        if (!window.WebSocket)
			return 0;

        const ws = new WebSocket(url);
        ws.binaryType = 'arraybuffer';

        const id = ctx.nextId++;
        ctx.map[id] = ws;

        return id;
    }, pUrl);
}

static void wsDeleteWebSocket(int ws){
	ensureWsInit();

	EM_ASM({
		const ws = $0;

		const ctx = globalThis.__dc_ws;
		const webSocket = ctx.map[ws];

		if (webSocket) {
			webSocket.close();
			webSocket.rtcUserDeleted = true;
			delete ctx.map[ws];
		}
	}, ws);
}

static void wsSetOpenCallback(int ws, void (*openCallback)(void *)){
	ensureWsInit();

	EM_ASM({
		const ws = $0;

		if (!ws)
			return;

		const ctx = globalThis.__dc_ws;
		const webSocket = ctx.map[ws];

		if (!webSocket)
			return;

		const cb = function() {
			if (!webSocket.rtcUserDeleted)
				ctx.getFn($1)(webSocket.rtcUserPointer || 0);
		};

		webSocket.onopen = cb;

		if (webSocket.readyState == 1)
			setTimeout(cb, 0);
	}, ws, openCallback);
}

static void wsSetErrorCallback(int ws, void (*errorCallback)(const char *, void *)){
	ensureWsInit();

	EM_ASM({
		const ws = $0;

		if (!ws)
			return;

		const ctx = globalThis.__dc_ws;
		const webSocket = ctx.map[ws];

		if (!webSocket)
			return;

		webSocket.onerror = function() {
			if (!webSocket.rtcUserDeleted)
	        	ctx.getFn($1)(0, webSocket.rtcUserPointer || 0);
		};
	}, ws, errorCallback);
}

static void wsSetMessageCallback(int ws, void (*messageCallback)(const char *, int, void *)){
	ensureWsInit();

	EM_ASM({
		const ws = $0;
		const cbPtr = $1;

		if (!ws)
			return;

		const ctx = globalThis.__dc_ws;
		const webSocket = ctx.map[ws];

		if (!webSocket)
			return;

		webSocket.onmessage = function(evt) {
			if (webSocket.rtcUserDeleted)
				return;

			if (typeof evt.data == 'string') {
				const pStr = ctx.allocUTF8(evt.data);
				ctx.getFn(cbPtr)(pStr, -1, webSocket.rtcUserPointer || 0);
				ctx.free(pStr);
			} else {
				const byteArray = new Uint8Array(evt.data);
				const size = byteArray.byteLength;
				const pBuffer = ctx.malloc(size);

				const heapBytes = ctx.getHeapU8().subarray(pBuffer, pBuffer + size);
				heapBytes.set(byteArray);

				const userPointer = webSocket.rtcUserPointer || 0;
				ctx.getFn(cbPtr)(pBuffer, size, userPointer);
				ctx.free(pBuffer);
			}
		};

		webSocket.onclose = function() {
			if (!webSocket.rtcUserDeleted)
				ctx.getFn(cbPtr)(0, 0, webSocket.rtcUserPointer || 0);
		};
	}, ws, messageCallback);
}

static int wsSendMessage(int ws, const char *buffer, int size){
	ensureWsInit();

	return EM_ASM_INT(({
        const ws = $0;
        const pBuffer = $1;
        const size = $2;

        if (!ws)
			return -1;

        const ctx = globalThis.__dc_ws;
        const webSocket = ctx.map[ws];

        if (!webSocket || webSocket.readyState !== 1)
			return -1;

        if (size >= 0) {
            const heapBytes = ctx.getHeapU8().subarray(pBuffer, pBuffer + size);

            if (heapBytes.buffer instanceof ArrayBuffer) {
                webSocket.send(heapBytes);
            } else {
                const byteArray = new Uint8Array(size);
                byteArray.set(heapBytes);
                webSocket.send(byteArray);
            }

            return size;
        } else {
            const str = ctx.readUTF8(pBuffer);
            webSocket.send(str);
            return ctx.encoder.encode(str).length;
        }
    }), ws, buffer, size);
}

static char *wsGetWebSocketUrl(int ws){
	ensureWsInit();

	return static_cast<char*>(EM_ASM_PTR({
		const ws = $0;

		if(!ws)
			return 0;

		const ctx = globalThis.__dc_ws;
		const webSocket = ctx.map[ws];
		return stringToNewUTF8(webSocket.url);
	}, ws));
}

static int wsGetWebSocketState(int ws){
	ensureWsInit();

	return EM_ASM_INT({
		const ws = $0;

		if(!ws)
			return WebSocket.CLOSED;

		const ctx = globalThis.__dc_ws;
		const webSocket = ctx.map[ws];
		return webSocket.readyState;
	}, ws);
}

static void wsSetUserPointer(int ws, void *ptr){
	ensureWsInit();

	EM_ASM({
		const ctx = globalThis.__dc_ws;
		const webSocket = ctx.map[$0];
		if(webSocket)
			webSocket.rtcUserPointer = $1;
	}, ws, ptr);
}

static void ensureWsInit() {
	static bool initialized = false;
    if (initialized) return;
    initialized = true;

    EM_ASM(({
        const decoder = new TextDecoder('utf-8');
        const encoder = new TextEncoder();

		function getFn(ptr) {
			if (!ptr)
				return null;

			if (typeof wasmExports !== 'undefined' && wasmExports.__indirect_function_table)
				return wasmExports.__indirect_function_table.get(ptr);

			if (typeof Module !== 'undefined' && Module['wasmTable'])
				return Module['wasmTable'].get(ptr);

			if (typeof wasmTable !== 'undefined')
				return wasmTable.get(ptr);

			throw new Error('Wasm indirect function table not found');
		}

		function getHeapU8() {
			if (typeof HEAPU8 !== 'undefined')
				return HEAPU8;

			if (typeof wasmExports !== 'undefined' && wasmExports.memory)
				return new Uint8Array(wasmExports.memory.buffer);

			if (typeof wasmMemory !== 'undefined')
				return new Uint8Array(wasmMemory.buffer);

			if (typeof Module !== 'undefined') {
				const desc = Object.getOwnPropertyDescriptor(Module, 'HEAPU8');
				if (desc && desc.value)
					return desc.value;
			}

			throw new Error('Wasm HEAPU8 not accessible');
		}

        const cMalloc = getFn($0);
        const cFree = getFn($1);

        globalThis.__dc_ws = {
            map: {},
            nextId: 1,
            decoder: decoder,
            encoder: encoder,
			malloc: cMalloc,
            free: cFree,
			getFn: getFn,
			getHeapU8: getHeapU8,
			allocUTF8: function(str) {
				if (str == null)
					return 0;

				const bytes = encoder.encode(String(str));
				const ptr = cMalloc(bytes.length + 1);

				if (!ptr)
					return 0;

				const heap = getHeapU8();
				heap.set(bytes, ptr);
				heap[ptr + bytes.length] = 0;

				return ptr;
			},
			readUTF8: function(ptr) {
                if (!ptr)
					return "";

                const heap = getHeapU8();
                let end = ptr;
                while (heap[end] !== 0) end++;

                return decoder.decode(heap.slice(ptr, end));
            },
        };
    }), &std::malloc, &std::free);
}

namespace rtc {

void WebSocket::OpenCallback(void *ptr) {
	WebSocket *w = static_cast<WebSocket *>(ptr);
	if (w)
		w->triggerOpen();
}

void WebSocket::ErrorCallback(const char *error, void *ptr) {
	WebSocket *w = static_cast<WebSocket *>(ptr);
	if (w)
		w->triggerError(string(error ? error : "unknown"));
}

void WebSocket::MessageCallback(const char *data, int size, void *ptr) {
	WebSocket *w = static_cast<WebSocket *>(ptr);
	if (w) {
		if (data) {
			if (size >= 0) {
				auto b = reinterpret_cast<const byte *>(data);
				w->triggerMessage(binary(b, b + size));
			} else {
				w->triggerMessage(string(data));
			}
		} else {
			w->close();
			w->triggerClosed();
		}
	}
}

WebSocket::WebSocket() : mId(0), mConnected(false) {}

WebSocket::~WebSocket() { close(); }

void WebSocket::open(const string &url) {
	close();

	mId = wsCreateWebSocket(url.c_str());

	wsSetUserPointer(mId, this);
	wsSetOpenCallback(mId, OpenCallback);
	wsSetErrorCallback(mId, ErrorCallback);
	wsSetMessageCallback(mId, MessageCallback);
}

void WebSocket::close() {
	mConnected = false;
	if (mId) {
		wsDeleteWebSocket(mId);
		mId = 0;
	}
}

bool WebSocket::isOpen() const { return mConnected; }

bool WebSocket::isClosed() const { return mId == 0; }

bool WebSocket::send(message_variant message) {
	if (!mId)
		return false;

	return std::visit(
	    overloaded{[this](const binary &b) {
		               auto data = reinterpret_cast<const char *>(b.data());
		               return wsSendMessage(mId, data, int(b.size())) >= 0;
	               },
	               [this](const string &s) { return wsSendMessage(mId, s.c_str(), -1) >= 0; }},
	    std::move(message));
}

bool WebSocket::send(const byte *data, size_t size) {
	if (!mId)
		return false;

	return wsSendMessage(mId, reinterpret_cast<const char *>(data), int(size)) >= 0;
}

WebSocket::State WebSocket::readyState() const {
	if (!mId)
		return State::Closed;

	return static_cast<State>(wsGetWebSocketState(mId));
}

optional<string> WebSocket::url() const {
	if (mId) {
		char *url = wsGetWebSocketUrl(mId);
		if (url) {
			string result(url);
			free(url);
			return result;
		}
	}
	return std::nullopt;
}

void WebSocket::triggerOpen() {
	mConnected = true;
	Channel::triggerOpen();
}

std::ostream &operator<<(std::ostream &out, WebSocket::State state) {
	using State = WebSocket::State;
	const char *str;
	switch (state) {
	case State::Connecting:
		str = "connecting";
		break;
	case State::Open:
		str = "open";
		break;
	case State::Closing:
		str = "closing";
		break;
	case State::Closed:
		str = "closed";
		break;
	default:
		str = "unknown";
		break;
	}
	return out << str;
}

} // namespace rtc
