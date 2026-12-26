#include "hacks.hpp"

#include <emscripten/emscripten.h>

#include <cstdlib>

static void ensureRtcInit();

int rtcCreatePeerConnection(const char **pUrls, const char **pUsernames, const char **pPasswords, int nIceServers) {
	ensureRtcInit();

	return DC_EM_ASM_INT(R"JS(
		const pUrls = $0;
		const pUsernames = $1;
		const pPasswords = $2;
		const nIceServers = $3;

		if (!window.RTCPeerConnection)
			return 0;

		const dc = globalThis.__dc;
		const ctx = globalThis.__dc_rtc;
		const heap = dc.getHeapU8();
		const view = new DataView(heap.buffer, heap.byteOffset, heap.byteLength);
		const iceServers = [];

		for (let i = 0; i < nIceServers; ++i) {
			const offset = i * 4;
			const url = dc.readUTF8(view.getUint32(pUrls + offset, true));
			const username = dc.readUTF8(view.getUint32(pUsernames + offset, true));
			const password = dc.readUTF8(view.getUint32(pPasswords + offset, true));

			if (username === "") {
				iceServers.push({
					urls: [url],
				});
			} else {
				iceServers.push({
					urls: [url],
					username: username,
					credential: password,
				});
			}
		}

		const config = {
			iceServers: iceServers,
		};

		return ctx.registerPeerConnection(new RTCPeerConnection(config));
	)JS", pUrls, pUsernames, pPasswords, nIceServers);
}

void rtcDeletePeerConnection(int pc) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const ctx = globalThis.__dc_rtc;
		const peerConnection = ctx.peerConnectionsMap[$0];
		if (peerConnection) {
			peerConnection.close();
			peerConnection.rtcUserDeleted = true;
			delete ctx.peerConnectionsMap[$0];
		}
	)JS", pc);
}

char *rtcGetLocalDescription(int pc) {
	ensureRtcInit();

	return static_cast<char *>(DC_EM_ASM_PTR(R"JS(
		const pc = $0;

		if (!pc)
			return 0;

		const ctx = globalThis.__dc_rtc;
		const peerConnection = ctx.peerConnectionsMap[pc];
		if (!peerConnection)
			return 0;

		const localDescription = peerConnection.localDescription;
		if (!localDescription)
			return 0;

		return globalThis.__dc.allocUTF8(localDescription.sdp);
	)JS", pc));
}

char *rtcGetLocalDescriptionType(int pc) {
	ensureRtcInit();

	return static_cast<char *>(DC_EM_ASM_PTR(R"JS(
		const pc = $0;

		if (!pc)
			return 0;

		const ctx = globalThis.__dc_rtc;
		const peerConnection = ctx.peerConnectionsMap[pc];
		if (!peerConnection)
			return 0;

		const localDescription = peerConnection.localDescription;
		if (!localDescription)
			return 0;

		return globalThis.__dc.allocUTF8(localDescription.type);
	)JS", pc));
}

char *rtcGetRemoteDescription(int pc) {
	ensureRtcInit();

	return static_cast<char *>(DC_EM_ASM_PTR(R"JS(
		const pc = $0;

		if (!pc)
			return 0;

		const ctx = globalThis.__dc_rtc;
		const peerConnection = ctx.peerConnectionsMap[pc];
		if (!peerConnection)
			return 0;

		const remoteDescription = peerConnection.remoteDescription;
		if (!remoteDescription)
			return 0;

		return globalThis.__dc.allocUTF8(remoteDescription.sdp);
	)JS", pc));
}

char *rtcGetRemoteDescriptionType(int pc) {
	ensureRtcInit();

	return static_cast<char *>(DC_EM_ASM_PTR(R"JS(
		const pc = $0;

		if (!pc)
			return 0;

		const ctx = globalThis.__dc_rtc;
		const peerConnection = ctx.peerConnectionsMap[pc];
		if (!peerConnection)
			return 0;

		const remoteDescription = peerConnection.remoteDescription;
		if (!remoteDescription)
			return 0;

		return globalThis.__dc.allocUTF8(remoteDescription.type);
	)JS", pc));
}

int rtcCreateDataChannel(int pc, const char *label, bool unordered, int maxRetransmits, int maxPacketLifeTime) {
	ensureRtcInit();

	return DC_EM_ASM_INT(R"JS(
		const pc = $0;
		const pLabel = $1;
		const unordered = $2;
		const maxRetransmits = $3;
		const maxPacketLifeTime = $4;

		if (!pc)
			return 0;

		const ctx = globalThis.__dc_rtc;
		const label = globalThis.__dc.readUTF8(pLabel);
		const peerConnection = ctx.peerConnectionsMap[pc];
		if (!peerConnection)
			return 0;

		const datachannelInit = {
			ordered: !unordered,
		};

		if (maxRetransmits >= 0)
			datachannelInit.maxRetransmits = maxRetransmits;
		else if (maxPacketLifeTime >= 0)
			datachannelInit.maxPacketLifeTime = maxPacketLifeTime;

		const channel = peerConnection.createDataChannel(label, datachannelInit);
		return ctx.registerDataChannel(channel);
	)JS", pc, label, unordered ? 1 : 0, maxRetransmits, maxPacketLifeTime);
}

void rtcSetDataChannelCallback(int pc, void (*dataChannelCallback)(int, void *)) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const pc = $0;
		const cbPtr = $1;

		if (!pc)
			return;

		const ctx = globalThis.__dc_rtc;
		const peerConnection = ctx.peerConnectionsMap[pc];
		if (!peerConnection)
			return;

		peerConnection.ondatachannel = function(evt) {
			if (peerConnection.rtcUserDeleted)
				return;

			const dc = ctx.registerDataChannel(evt.channel);
			const userPointer = peerConnection.rtcUserPointer || 0;
			globalThis.__dc.getFn(cbPtr)(dc, userPointer);
		};
	)JS", pc, dataChannelCallback);
}

void rtcSetLocalDescriptionCallback(int pc, void (*descriptionCallback)(const char *, const char *, void *)) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const pc = $0;
		if (!pc)
			return;

		const ctx = globalThis.__dc_rtc;
		const peerConnection = ctx.peerConnectionsMap[pc];
		if (peerConnection)
			peerConnection.rtcDescriptionCallback = $1;
	)JS", pc, descriptionCallback);
}

void rtcSetLocalCandidateCallback(int pc, void (*candidateCallback)(const char *, const char *, void *)) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const pc = $0;
		if (!pc)
			return;

		const ctx = globalThis.__dc_rtc;
		const peerConnection = ctx.peerConnectionsMap[pc];
		if (peerConnection)
			peerConnection.rtcCandidateCallback = $1;
	)JS", pc, candidateCallback);
}

void rtcSetStateChangeCallback(int pc, void (*stateChangeCallback)(int, void *)) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const pc = $0;
		if (!pc)
			return;

		const ctx = globalThis.__dc_rtc;
		const peerConnection = ctx.peerConnectionsMap[pc];
		if (peerConnection)
			peerConnection.rtcStateChangeCallback = $1;
	)JS", pc, stateChangeCallback);
}

void rtcSetIceStateChangeCallback(int pc, void (*iceStateChangeCallback)(int, void *)) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const pc = $0;
		if (!pc)
			return;

		const ctx = globalThis.__dc_rtc;
		const peerConnection = ctx.peerConnectionsMap[pc];
		if (peerConnection)
			peerConnection.rtcIceStateChangeCallback = $1;
	)JS", pc, iceStateChangeCallback);
}

void rtcSetGatheringStateChangeCallback(int pc, void (*gatheringStateChangeCallback)(int, void *)) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const pc = $0;
		if (!pc)
			return;

		const ctx = globalThis.__dc_rtc;
		const peerConnection = ctx.peerConnectionsMap[pc];
		if (peerConnection)
			peerConnection.rtcGatheringStateChangeCallback = $1;
	)JS", pc, gatheringStateChangeCallback);
}

void rtcSetSignalingStateChangeCallback(int pc, void (*signalingStateChangeCallback)(int, void *)) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const pc = $0;
		if (!pc)
			return;

		const ctx = globalThis.__dc_rtc;
		const peerConnection = ctx.peerConnectionsMap[pc];
		if (peerConnection)
			peerConnection.rtcSignalingStateChangeCallback = $1;
	)JS", pc, signalingStateChangeCallback);
}

void rtcSetRemoteDescription(int pc, const char *sdp, const char *type) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const pc = $0;
		const ctx = globalThis.__dc_rtc;
		const peerConnection = ctx.peerConnectionsMap[pc];
		if (!peerConnection)
			return;

		const description = new RTCSessionDescription({
			sdp: globalThis.__dc.readUTF8($1),
			type: globalThis.__dc.readUTF8($2),
		});

		peerConnection.setRemoteDescription(description)
			.then(function() {
				if (peerConnection.rtcUserDeleted)
					return;

				if (description.type === 'offer') {
					peerConnection.createAnswer()
						.then(function(answer) {
							return ctx.handleDescription(peerConnection, answer);
						})
						.catch(function(err) {
							console.error(err);
						});
				}
			})
			.catch(function(err) {
				console.error(err);
			});
	)JS", pc, sdp, type);
}

void rtcAddRemoteCandidate(int pc, const char *candidate, const char *mid) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const pc = $0;
		const ctx = globalThis.__dc_rtc;
		const peerConnection = ctx.peerConnectionsMap[pc];
		if (!peerConnection)
			return;

		const iceCandidate = new RTCIceCandidate({
			candidate: globalThis.__dc.readUTF8($1),
			sdpMid: globalThis.__dc.readUTF8($2),
		});

		peerConnection.addIceCandidate(iceCandidate)
			.catch(function(err) {
				console.error(err);
			});
	)JS", pc, candidate, mid);
}

void rtcDeleteDataChannel(int dc) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const ctx = globalThis.__dc_rtc;
		const dataChannel = ctx.dataChannelsMap[$0];
		if (dataChannel) {
			dataChannel.rtcUserDeleted = true;
			delete ctx.dataChannelsMap[$0];
		}
	)JS", dc);
}

void rtcCloseDataChannel(int dc) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const dc = $0;
		if (!dc)
			return;

		const ctx = globalThis.__dc_rtc;
		const dataChannel = ctx.dataChannelsMap[dc];
		if (dataChannel)
			dataChannel.close();
	)JS", dc);
}

int rtcGetDataChannelLabel(int dc, char *buffer, int size) {
	ensureRtcInit();

	return DC_EM_ASM_INT(R"JS(
		const dc = $0;
		const pBuffer = $1;
		const size = $2;

		if (!dc)
			return 0;

		const ctx = globalThis.__dc_rtc;
		const dataChannel = ctx.dataChannelsMap[dc];
		if (!dataChannel)
			return 0;

		const dcHelper = globalThis.__dc;
		const label = dataChannel.label;
		const bytes = dcHelper.encoder.encode(label);

		if (pBuffer && size > 0) {
			const len = Math.min(bytes.length, size - 1);
			const heap = dcHelper.getHeapU8();
			heap.set(bytes.subarray(0, len), pBuffer);
			heap[pBuffer + len] = 0;
		}

		return bytes.length;
	)JS", dc, buffer, size);
}

int rtcGetDataChannelUnordered(int dc) {
	ensureRtcInit();

	return DC_EM_ASM_INT(R"JS(
		const dc = $0;
		if (!dc)
			return 0;

		const ctx = globalThis.__dc_rtc;
		const dataChannel = ctx.dataChannelsMap[dc];
		return dataChannel ? (dataChannel.ordered ? 0 : 1) : 0;
	)JS", dc);
}

int rtcGetDataChannelMaxPacketLifeTime(int dc) {
	ensureRtcInit();

	return DC_EM_ASM_INT(R"JS(
		const dc = $0;
		if (!dc)
			return -1;

		const ctx = globalThis.__dc_rtc;
		const dataChannel = ctx.dataChannelsMap[dc];
		if (!dataChannel)
			return -1;

		return dataChannel.maxPacketLifeTime !== null ? dataChannel.maxPacketLifeTime : -1;
	)JS", dc);
}

int rtcGetDataChannelMaxRetransmits(int dc) {
	ensureRtcInit();

	return DC_EM_ASM_INT(R"JS(
		const dc = $0;
		if (!dc)
			return -1;

		const ctx = globalThis.__dc_rtc;
		const dataChannel = ctx.dataChannelsMap[dc];
		if (!dataChannel)
			return -1;

		return dataChannel.maxRetransmits !== null ? dataChannel.maxRetransmits : -1;
	)JS", dc);
}

void rtcSetOpenCallback(int dc, void (*openCallback)(void *)) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const dc = $0;
		const cbPtr = $1;

		if (!dc)
			return;

		const ctx = globalThis.__dc_rtc;
		const dataChannel = ctx.dataChannelsMap[dc];
		if (!dataChannel)
			return;

		const cb = function() {
			if (!dataChannel.rtcUserDeleted)
				globalThis.__dc.getFn(cbPtr)(dataChannel.rtcUserPointer || 0);
		};

		dataChannel.onopen = cb;

		if (dataChannel.readyState === 'open')
			setTimeout(cb, 0);
	)JS", dc, openCallback);
}

void rtcSetErrorCallback(int dc, void (*errorCallback)(const char *, void *)) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const dc = $0;
		const cbPtr = $1;

		if (!dc)
			return;

		const ctx = globalThis.__dc_rtc;
		const dataChannel = ctx.dataChannelsMap[dc];
		if (!dataChannel)
			return;

		dataChannel.onerror = function(evt) {
			if (dataChannel.rtcUserDeleted)
				return;

			const dcHelper = globalThis.__dc;
			const userPointer = dataChannel.rtcUserPointer || 0;
			const pError = evt.message ? dcHelper.allocUTF8(evt.message) : 0;
			dcHelper.getFn(cbPtr)(pError, userPointer);
			dcHelper.free(pError);
		};
	)JS", dc, errorCallback);
}

void rtcSetMessageCallback(int dc, void (*messageCallback)(const char *, int, void *)) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const dc = $0;
		const cbPtr = $1;

		if (!dc)
			return;

		const ctx = globalThis.__dc_rtc;
		const dataChannel = ctx.dataChannelsMap[dc];
		if (!dataChannel)
			return;

		dataChannel.onmessage = function(evt) {
			if (dataChannel.rtcUserDeleted)
				return;

			const dcHelper = globalThis.__dc;
			const userPointer = dataChannel.rtcUserPointer || 0;

			if (typeof evt.data == 'string') {
				const pStr = dcHelper.allocUTF8(evt.data);
				dcHelper.getFn(cbPtr)(pStr, -1, userPointer);
				dcHelper.free(pStr);
			} else {
				const byteArray = new Uint8Array(evt.data);
				const size = byteArray.length;
				const pBuffer = dcHelper.malloc(size);

				const heapBytes = dcHelper.getHeapU8().subarray(pBuffer, pBuffer + size);
				heapBytes.set(byteArray);

				dcHelper.getFn(cbPtr)(pBuffer, size, userPointer);
				dcHelper.free(pBuffer);
			}
		};

		dataChannel.onclose = function() {
			if (!dataChannel.rtcUserDeleted)
				globalThis.__dc.getFn(cbPtr)(0, 0, dataChannel.rtcUserPointer || 0);
		};
	)JS", dc, messageCallback);
}

void rtcSetBufferedAmountLowCallback(int dc, void (*bufferedAmountLowCallback)(void *)) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const dc = $0;
		const cbPtr = $1;

		if (!dc)
			return;

		const ctx = globalThis.__dc_rtc;
		const dataChannel = ctx.dataChannelsMap[dc];
		if (!dataChannel)
			return;

		dataChannel.onbufferedamountlow = function() {
			if (!dataChannel.rtcUserDeleted)
				globalThis.__dc.getFn(cbPtr)(dataChannel.rtcUserPointer || 0);
		};
	)JS", dc, bufferedAmountLowCallback);
}

int rtcGetBufferedAmount(int dc) {
	ensureRtcInit();

	return DC_EM_ASM_INT(R"JS(
		const dc = $0;
		if (!dc)
			return 0;

		const ctx = globalThis.__dc_rtc;
		const dataChannel = ctx.dataChannelsMap[dc];
		return dataChannel ? dataChannel.bufferedAmount : 0;
	)JS", dc);
}

void rtcSetBufferedAmountLowThreshold(int dc, int threshold) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const dc = $0;
		if (!dc)
			return;

		const ctx = globalThis.__dc_rtc;
		const dataChannel = ctx.dataChannelsMap[dc];
		if (dataChannel)
			dataChannel.bufferedAmountLowThreshold = $1;
	)JS", dc, threshold);
}

int rtcSendMessage(int dc, const char *buffer, int size) {
	ensureRtcInit();

	return DC_EM_ASM_INT(R"JS(
		const dc = $0;
		const pBuffer = $1;
		const size = $2;

		if (!dc)
			return -1;

		const ctx = globalThis.__dc_rtc;
		const dataChannel = ctx.dataChannelsMap[dc];

		if (!dataChannel || dataChannel.readyState !== 'open')
			return -1;

		const dcHelper = globalThis.__dc;

		if (size >= 0) {
			const heapBytes = dcHelper.getHeapU8().subarray(pBuffer, pBuffer + size);

			if (heapBytes.buffer instanceof ArrayBuffer) {
				dataChannel.send(heapBytes);
			} else {
				const byteArray = new Uint8Array(new ArrayBuffer(size));
				byteArray.set(heapBytes);
				dataChannel.send(byteArray);
			}

			return size;
		} else {
			const str = dcHelper.readUTF8(pBuffer);
			dataChannel.send(str);
			return dcHelper.encoder.encode(str).length;
		}
	)JS", dc, buffer, size);
}

void rtcSetUserPointer(int i, void *ptr) {
	ensureRtcInit();

	DC_EM_ASM(R"JS(
		const ctx = globalThis.__dc_rtc;
		if (ctx.peerConnectionsMap[$0])
			ctx.peerConnectionsMap[$0].rtcUserPointer = $1;
		if (ctx.dataChannelsMap[$0])
			ctx.dataChannelsMap[$0].rtcUserPointer = $1;
	)JS", i, ptr);
}

void ensureDcInit() {
	static bool initialized = false;
	if (initialized)
		return;
	initialized = true;

	DC_EM_ASM(R"JS(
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

		globalThis.__dc = {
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
				while (heap[end] !== 0)
					end++;

				return decoder.decode(heap.slice(ptr, end));
			},
		};
	)JS", &std::malloc, &std::free);
}

static void ensureRtcInit() {
	static bool initialized = false;
	if (initialized)
		return;
	initialized = true;

	ensureDcInit();

	DC_EM_ASM(R"JS(
		const dc = globalThis.__dc;

		const ctx = {
			peerConnectionsMap: {},
			dataChannelsMap: {},
			nextId: 1,

			updateSelectedPair: function(peerConnection) {
				peerConnection.getStats().then(function(stats) {
					let transport = null;
					stats.forEach(function(r) {
						if (r.type === 'transport')
							transport = r;
					});
					if (!transport || !transport.selectedCandidatePairId)
						return;

					let pair = null;
					stats.forEach(function(r) {
						if (r.id === transport.selectedCandidatePairId)
							pair = r;
					});
					if (!pair)
						return;

					let local = null;
					let remote = null;
					stats.forEach(function(r) {
						if (r.id === pair.localCandidateId)
							local = r;
						if (r.id === pair.remoteCandidateId)
							remote = r;
					});
					if (!local || !remote)
						return;

					peerConnection.__selectedCandidatePair = {
						localType: local.candidateType || "",
						remoteType: remote.candidateType || "",
					};
				});
			},

			registerPeerConnection: function(peerConnection) {
				const pc = ctx.nextId++;
				ctx.peerConnectionsMap[pc] = peerConnection;
				peerConnection.onnegotiationneeded = function() {
					peerConnection.createOffer()
						.then(function(offer) {
							return ctx.handleDescription(peerConnection, offer);
						})
						.catch(function(err) {
							console.error(err);
						});
				};
				peerConnection.onicecandidate = function(evt) {
					if (evt.candidate && evt.candidate.candidate)
						ctx.handleCandidate(peerConnection, evt.candidate);
				};
				peerConnection.onconnectionstatechange = function() {
					ctx.handleConnectionStateChange(peerConnection, peerConnection.connectionState);
				};
				peerConnection.oniceconnectionstatechange = function() {
					if (peerConnection.iceConnectionState === 'connected' || peerConnection.iceConnectionState === 'completed')
						ctx.updateSelectedPair(peerConnection);
					ctx.handleIceStateChange(peerConnection, peerConnection.iceConnectionState);
				};
				peerConnection.onicegatheringstatechange = function() {
					ctx.handleGatheringStateChange(peerConnection, peerConnection.iceGatheringState);
				};
				peerConnection.onsignalingstatechange = function() {
					if (peerConnection.signalingState === 'stable' && (peerConnection.iceConnectionState === 'connected' || peerConnection.iceConnectionState === 'completed'))
						ctx.updateSelectedPair(peerConnection);
					ctx.handleSignalingStateChange(peerConnection, peerConnection.signalingState);
				};
				return pc;
			},

			registerDataChannel: function(dataChannel) {
				const dc = ctx.nextId++;
				ctx.dataChannelsMap[dc] = dataChannel;
				dataChannel.binaryType = 'arraybuffer';
				return dc;
			},

			handleDescription: function(peerConnection, description) {
				return peerConnection.setLocalDescription(description)
					.then(function() {
						if (peerConnection.rtcUserDeleted)
							return;
						if (!peerConnection.rtcDescriptionCallback)
							return;

						const desc = peerConnection.localDescription;
						const pSdp = dc.allocUTF8(desc.sdp);
						const pType = dc.allocUTF8(desc.type);
						const callback = peerConnection.rtcDescriptionCallback;
						const userPointer = peerConnection.rtcUserPointer || 0;
						dc.getFn(callback)(pSdp, pType, userPointer);
						dc.free(pSdp);
						dc.free(pType);
					});
			},

			handleCandidate: function(peerConnection, candidate) {
				if (peerConnection.rtcUserDeleted)
					return;
				if (!peerConnection.rtcCandidateCallback)
					return;

				const pCandidate = dc.allocUTF8(candidate.candidate);
				const pSdpMid = dc.allocUTF8(candidate.sdpMid);
				const candidateCallback = peerConnection.rtcCandidateCallback;
				const userPointer = peerConnection.rtcUserPointer || 0;
				dc.getFn(candidateCallback)(pCandidate, pSdpMid, userPointer);
				dc.free(pCandidate);
				dc.free(pSdpMid);
			},

			handleConnectionStateChange: function(peerConnection, connectionState) {
				if (peerConnection.rtcUserDeleted)
					return;
				if (!peerConnection.rtcStateChangeCallback)
					return;

				const map = {
					'new': 0,
					'connecting': 1,
					'connected': 2,
					'disconnected': 3,
					'failed': 4,
					'closed': 5,
				};
				if (connectionState in map) {
					const stateChangeCallback = peerConnection.rtcStateChangeCallback;
					const userPointer = peerConnection.rtcUserPointer || 0;
					dc.getFn(stateChangeCallback)(map[connectionState], userPointer);
				}
			},

			handleIceStateChange: function(peerConnection, iceConnectionState) {
				if (peerConnection.rtcUserDeleted)
					return;
				if (!peerConnection.rtcIceStateChangeCallback)
					return;

				const map = {
					'new': 0,
					'checking': 1,
					'connected': 2,
					'completed': 3,
					'failed': 4,
					'disconnected': 5,
					'closed': 6,
				};
				if (iceConnectionState in map) {
					const iceStateChangeCallback = peerConnection.rtcIceStateChangeCallback;
					const userPointer = peerConnection.rtcUserPointer || 0;
					dc.getFn(iceStateChangeCallback)(map[iceConnectionState], userPointer);
				}
			},

			handleGatheringStateChange: function(peerConnection, iceGatheringState) {
				if (peerConnection.rtcUserDeleted)
					return;
				if (!peerConnection.rtcGatheringStateChangeCallback)
					return;

				const map = {
					'new': 0,
					'gathering': 1,
					'complete': 2,
				};
				if (iceGatheringState in map) {
					const gatheringStateChangeCallback = peerConnection.rtcGatheringStateChangeCallback;
					const userPointer = peerConnection.rtcUserPointer || 0;
					dc.getFn(gatheringStateChangeCallback)(map[iceGatheringState], userPointer);
				}
			},

			handleSignalingStateChange: function(peerConnection, signalingState) {
				if (peerConnection.rtcUserDeleted)
					return;
				if (!peerConnection.rtcSignalingStateChangeCallback)
					return;

				const map = {
					'stable': 0,
					'have-local-offer': 1,
					'have-remote-offer': 2,
					'have-local-pranswer': 3,
					'have-remote-pranswer': 4,
				};
				if (signalingState in map) {
					const signalingStateChangeCallback = peerConnection.rtcSignalingStateChangeCallback;
					const userPointer = peerConnection.rtcUserPointer || 0;
					dc.getFn(signalingStateChangeCallback)(map[signalingState], userPointer);
				}
			},
		};

		globalThis.__dc_rtc = ctx;
	)JS");
}
