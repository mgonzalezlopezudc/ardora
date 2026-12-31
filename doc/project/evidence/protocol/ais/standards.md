# AIS standards family

> **Kind:** what · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [Standards test procedure](https://github.com/mgonzalezlopezudc/inet/blob/ef94929e863362c38c09483343cd15b94ec61b4e/doc/project/guide/derive-tests-from-a-standard.md)

| Document | Role |
| --- | --- |
| [ITU-R M.1371-6, February 2026](https://www.itu.int/rec/R-REC-M.1371-6-202602-I/en) | Base recommendation for terrestrial VHF data link timing, access, framing and message layout. |
| [Radio Regulations Appendix 18](https://search.itu.int/history/HistoryDigitalCollectionDocLibrary/1.49.48.en.102.pdf#page=332) and [ITU-R M.1084-5 Annex 4](https://www.itu.int/rec/R-REC-M.1084-5-201203-I/en) | Marine VHF channel designators and frequency mapping. |
| [ISO/IEC 13239:2002](https://www.iso.org/standard/37010.html) | HDLC framing reference cited by M.1371-6. |
| [RFC 1662 Appendix C](https://www.rfc-editor.org/rfc/rfc1662.html#appendix-C) | Independent reflected HDLC CRC calculation. |

The [local standards archive](../../standard/archive.md) holds the pinned sources
and corpus in `../ardora-standards` relative to the ARDORA checkout, unless
`ARDORA_STANDARDS_ROOT` selects another directory.
The licensed ISO/IEC text is unavailable in that archive.

## AIS sentence export

ARDORA selects [NMEA 0183 version 4.30](https://www.nmea.org/nmea-0183.html)
(December 2023) for VDM and VDO sentence export. This is a project target.
The publisher confirms the edition. The local archive lacks the licensed
sentence definitions. Keep the two [encoding](../../../../../tests/protocol/ais/AisNmeaEncoding.test)
and [observation](../../../../../tests/protocol/ais/AisNmeaObservation.test)
fixtures as local checks until comparison with the licensed rules for
fragment sequencing, fill bits and checksums. No electrical interface or
serial timing is claimed.
