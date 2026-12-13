$NOLIST NOSYMLIST	; keep this file out of every module's listing and symbol table
; The SMARTRA immobiliser link by name, the value in the name (Bosch's SMARTRA III protocol
; specification F005VP0801, which keeps the SMARTRA 2 protocol this firmware speaks). A frame from
; the ECU is address 49h, length (the bytes after it), action, data, checksum (the sum of all bytes
; but the address); the SMARTRA's answer is 69h, length, data, checksum. 4800 baud, 8 data bits,
; 2 stop bits, one wire. tools/gen_c_headers.py makes build/gen/include/smartra_ids.h from this file.

;@enum smartra_addr
SMARTRA_ADDR_0x49_TO_SMARTRA     EQU  049H   ; ASCII 'I'
SMARTRA_ADDR_0x69_TO_ECU         EQU  069H   ; ASCII 'i'

;@enum smartra_action
; the first byte after the length in the ECU's frame; the SMARTRA answers 06h and 57h with the same
; byte, the reads with their data, and any of them with 15h (NAK)
SMARTRA_ACT_0x06_ACK             EQU  006H   ; is the SMARTRA there (answer within 5 ms)
SMARTRA_ACT_0x15_NAK             EQU  015H   ; in the answer: then the error code (smartra_nak)
SMARTRA_ACT_0x41_AUTHENTICATE    EQU  041H   ; RN1-4, ELP1-4 (the encrypted lock password); answer EKP1-4 (150 ms)
SMARTRA_ACT_0x4B_IDE             EQU  04BH   ; the transponder's 32-bit ID (110 ms); SMARTRA 3 also takes RN1-6
SMARTRA_ACT_0x4E_NEUTRALISE      EQU  04EH   ; SMARTRA 3 only, with the 9-byte PIN; not used here
SMARTRA_ACT_0x52_READ_PAGE       EQU  052H   ; a transponder page (00h-07h), 4 bytes (100 ms)
SMARTRA_ACT_0x53_VERSION         EQU  053H   ; the SMARTRA's software version in ASCII; not used here
SMARTRA_ACT_0x54_TEACH           EQU  054H   ; SMARTRA 3 only, with the 9-byte PIN; not used here
SMARTRA_ACT_0x57_WRITE_PAGES     EQU  057H   ; up to 3 pages: number and 4 bytes each (600 ms)

;@enum smartra_nak
; the error code after 15h
SMARTRA_NAK_0x01_ANTENNA         EQU  001H   ; antenna open or short circuit
SMARTRA_NAK_0x02_TRANSPONDER     EQU  002H   ; corrupt data, more than one transponder, or none
SMARTRA_NAK_0x03_INVALID_REQUEST EQU  003H   ; a bad request or checksum
SMARTRA_NAK_0x04_PASSWORD_MODE   EQU  004H   ; a page read or write while the transponder is in password mode: it is learnt
SMARTRA_NAK_0x05_LOCKED          EQU  005H   ; SMARTRA 3: wrong PIN three times, locked for 60 min
SMARTRA_NAK_0x11_WRITE_PAGE_1    EQU  011H   ; 1Ph: the write of page P failed
SMARTRA_NAK_0x12_WRITE_PAGE_2    EQU  012H
SMARTRA_NAK_0x13_WRITE_PAGE_3    EQU  013H
SMARTRA_NAK_0x14_WRITE_PAGE_4    EQU  014H
SMARTRA_NAK_0x15_WRITE_PAGE_5    EQU  015H
SMARTRA_NAK_0x16_WRITE_PAGE_6    EQU  016H
SMARTRA_NAK_0x17_WRITE_PAGE_7    EQU  017H

;@enum smartra_page
; the transponder pages the firmware reads or writes (Hitag2 layout)
SMARTRA_PAGE_0x01_PASSWORD       EQU  001H   ; the reader password; "MIKR" while the key is new (transport mode)
SMARTRA_PAGE_0x02_KEY            EQU  002H
SMARTRA_PAGE_0x03_CONFIG         EQU  003H   ; the configuration byte (0Eh here) and the transponder's password
