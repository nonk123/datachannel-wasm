#include "hacks.hpp"

int rtcCreatePeerConnection(const char **pUrls, const char **pUsernames, const char **pPasswords, int nIceServers) {

}

void rtcDeletePeerConnection(int pc) {

}

char *rtcGetLocalDescription(int pc) {

}

char *rtcGetLocalDescriptionType(int pc) {

}

char *rtcGetRemoteDescription(int pc) {

}

char *rtcGetRemoteDescriptionType(int pc) {

}

int rtcCreateDataChannel(int pc, const char *label, bool unordered, int maxRetransmits, int maxPacketLifeTime) {

}

void rtcSetDataChannelCallback(int pc, void (*dataChannelCallback)(int, void *)) {

}

void rtcSetLocalDescriptionCallback(int pc, void (*descriptionCallback)(const char *, const char *, void *)) {

}

void rtcSetLocalCandidateCallback(int pc, void (*candidateCallback)(const char *, const char *, void *)) {

}

void rtcSetStateChangeCallback(int pc, void (*stateChangeCallback)(int, void *)) {

}

void rtcSetIceStateChangeCallback(int pc, void (*iceStateChangeCallback)(int, void *)) {

}

void rtcSetGatheringStateChangeCallback(int pc, void (*gatheringStateChangeCallback)(int, void *)) {

}

void rtcSetSignalingStateChangeCallback(int pc, void (*signalingStateChangeCallback)(int, void *)) {

}

void rtcSetRemoteDescription(int pc, const char *sdp, const char *type) {

}

void rtcAddRemoteCandidate(int pc, const char *candidate, const char *mid) {

}


void rtcDeleteDataChannel(int dc) {

}

void rtcCloseDataChannel(int dc) {

}

int rtcGetDataChannelLabel(int dc, char *buffer, int size) {

}

int rtcGetDataChannelUnordered(int dc) {

}

int rtcGetDataChannelMaxPacketLifeTime(int dc) {

}

int rtcGetDataChannelMaxRetransmits(int dc) {

}

void rtcSetOpenCallback(int dc, void (*openCallback)(void *)) {

}

void rtcSetErrorCallback(int dc, void (*errorCallback)(const char *, void *)) {

}

void rtcSetMessageCallback(int dc, void (*messageCallback)(const char *, int, void *)) {

}

void rtcSetBufferedAmountLowCallback(int dc, void (*bufferedAmountLowCallback)(void *)) {

}

int rtcGetBufferedAmount(int dc) {

}

void rtcSetBufferedAmountLowThreshold(int dc, int threshold) {

}

int rtcSendMessage(int dc, const char *buffer, int size) {

}

void rtcSetUserPointer(int i, void *ptr) {

}
