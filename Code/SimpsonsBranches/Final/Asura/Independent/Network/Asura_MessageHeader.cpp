// Message header packing. Packed header: 8-bit message ID, optional 7-bit classification, optional guids (2-bit range
// index, then that many bits), a skipped bit, 32-bit sent time, optional 11-bit data size. IDs and classifications
// past the engine's ranges map into the project range from 0x8000.
#include "Asura_MemoryManagement_System.h"
#include "Asura_MessageHeader.h"
#include "Asura_BitPacker.h"
#include "Asura_Message.h"
#include "Asura_Mem.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static const unsigned int auGUID_RANGE_BITS[4] = { 2, 12, 18, 24 };

// Guid range index (2 bits) picked by size, and the bits a present guid takes (presence bit and index included).
static inline unsigned int GetGuidRangeIndex(unsigned int uGuid)
{
    unsigned int uRange;
    if (uGuid <= 3) {
        uRange = 0;
    } else if (uGuid <= 2047) {
        uRange = 1;
    } else {
        uRange = 3;
        if (uGuid <= 0x3ffff)
            uRange = 2;
    }
    return uRange;
}

static inline unsigned int GetGuidSizeRange(unsigned int uGuid)
{
    if (uGuid <= 3)
        return 0;
    if (uGuid <= 2047)
        return 1;
    if (uGuid <= 0x3ffff)
        return 2;
    return 3;
}

static inline unsigned int GetPackedGuidBits(unsigned int uGuid)
{
    if (uGuid == ASURA_GUID_UNREGISTERED)
        return 0;
    return auGUID_RANGE_BITS[GetGuidSizeRange(uGuid)] + 2;
}

// A project ID (from 0x8000) packs after the engine's usEngineCount IDs.
static inline unsigned short ToPackedRange(unsigned short usID, unsigned short usEngineCount)
{
    if (usID >= 0x8000)
        usID -= 0x8000 - usEngineCount;
    return usID;
}

// Packed size in bytes: bit count of every header field present, rounded up, plus the data.
static inline unsigned int GetPackedSize(unsigned short usClassification, unsigned int uTo, unsigned int uFrom,
                                         unsigned int uDataSize)
{
    unsigned int uBits = 13;
    if (usClassification)
        uBits = 20;
    uBits += GetPackedGuidBits(uTo);
    uBits += GetPackedGuidBits(uFrom);
    uBits += 32;
    if (uDataSize)
        uBits += 11;
    return (uBits + 7) / 8 + uDataSize;
}

unsigned int Asura_MessagePacking::PackMessageToBuffer(unsigned char *pucBuffer, unsigned int uBufferSize,
                                                       const Asura_Message &xMsg)
{
    unsigned short usClassification = xMsg.m_usEntityClassification;
    unsigned int uTo = xMsg.To;
    unsigned int uFrom = xMsg.From;
    float fSentTime = xMsg.SentTime;
    unsigned int uDataSize = xMsg.m_uDataSize;

    unsigned int uPackedSize = GetPackedSize(usClassification, uTo, uFrom, uDataSize);
    if (uPackedSize > uBufferSize)
        return 0;

    Asura_BitPacker xBitPacker(15);

    unsigned short usMsgID = xMsg.m_usMsgID;
    xBitPacker.Pack(ToPackedRange(usMsgID, ASURA_MSG_END_OF_ENGINE_MESSAGES), 8);

    if (usClassification) {
        xBitPacker.Pack(1, 1);
        xBitPacker.Pack(ToPackedRange(usClassification, AsuraEntityClass_LastEngineClassification), 7);
    } else {
        xBitPacker.Pack(0, 1);
    }

    if (uTo != 999) {
        xBitPacker.Pack(1, 1);
        unsigned int uRange = GetGuidRangeIndex(uTo);
        xBitPacker.Pack(uRange, 2);
        xBitPacker.Pack(uTo, auGUID_RANGE_BITS[uRange]);
    } else {
        xBitPacker.Pack(0, 1);
    }

    if (uFrom != 999) {
        xBitPacker.Pack(1, 1);
        unsigned int uRange = GetGuidRangeIndex(uFrom);
        xBitPacker.Pack(uRange, 2);
        xBitPacker.Pack(uFrom, auGUID_RANGE_BITS[uRange]);
    } else {
        xBitPacker.Pack(0, 1);
    }

    Asura_IntOrFloat xSentTime;
    xSentTime.F = fSentTime;
    xBitPacker.Pack(1, 1);
    xBitPacker.Pack(xSentTime.I, 32);

    if (uDataSize) {
        xBitPacker.Pack(1, 1);
        xBitPacker.Pack(uDataSize, 11);
    } else {
        xBitPacker.Pack(0, 1);
    }

    const unsigned char *pucPackerData;
    unsigned int uPackerDataLen;
    xBitPacker.GetResult(&pucPackerData, &uPackerDataLen);

    Asura_Mem::Platform_Copy(pucBuffer, pucPackerData, uPackerDataLen);

    Asura_Mem::Platform_Copy(pucBuffer + uPackerDataLen, xMsg.m_pData, uDataSize);

    return uPackedSize;
}

const void *Asura_MessagePacking::UnpackBufferToMessageHeader(const void *pData, Asura_MessageHeader &xMsgHeader)
{
    const unsigned char *pucData = (const unsigned char *)pData;
    Asura_BitUnpacker xBitUnpacker(pucData, 15);

    unsigned int uMsgID = xBitUnpacker.Unpack(8);
    if (uMsgID >= ASURA_MSG_END_OF_ENGINE_MESSAGES)
        uMsgID += ASURA_MSG_PROJECT_SPECIFIC - ASURA_MSG_END_OF_ENGINE_MESSAGES;
    xMsgHeader.m_usMsgID = uMsgID;

    if (xBitUnpacker.Unpack(1) ? true : false) {
        unsigned int uClassification = xBitUnpacker.Unpack(7);
        if (uClassification >= AsuraEntityClass_LastEngineClassification)
            uClassification += AsuraEntityClass_ProjectSpecific - AsuraEntityClass_LastEngineClassification;
        xMsgHeader.m_usEntityClassification = uClassification;
    } else {
        xMsgHeader.m_usEntityClassification = 0;
    }

    if (xBitUnpacker.Unpack(1) ? true : false)
        xMsgHeader.m_uToGuid = xBitUnpacker.Unpack(auGUID_RANGE_BITS[xBitUnpacker.Unpack(2)]);
    else
        xMsgHeader.m_uToGuid = ASURA_GUID_UNREGISTERED;

    if (xBitUnpacker.Unpack(1) ? true : false)
        xMsgHeader.m_uFromGuid = xBitUnpacker.Unpack(auGUID_RANGE_BITS[xBitUnpacker.Unpack(2)]);
    else
        xMsgHeader.m_uFromGuid = ASURA_GUID_UNREGISTERED;

    xBitUnpacker.Unpack(1);

    Asura_IntOrFloat xSentTime;
    xSentTime.I = xBitUnpacker.Unpack(32);
    xMsgHeader.m_fSentTime = xSentTime.F;

    if (xBitUnpacker.Unpack(1) ? true : false)
        xMsgHeader.m_uDataSize = xBitUnpacker.Unpack(11);
    else
        xMsgHeader.m_uDataSize = 0;

    return pucData + (xBitUnpacker.GetNextBitToRead() + 7) / 8;
}
