"""Synthetic A1843 HID reports for the Windows acceptance probe."""

def key_reports(released, battery):
    def report(modifier=0, key=0, special=0):
        data = bytearray(released)
        data[1], data[3], data[9] = modifier, key, special
        return bytes(data)

    strokes = [report(key=key) for key in (*range(0x3A, 0x46), *range(0x68, 0x6F))]
    strokes += [report(special=flag) for flag in (2, 1)]
    strokes += [report(modifier=mask) for mask in (4, 8, 64)]
    strokes.append(report(key=0x39))
    assert len(strokes) == 25 and len(set(strokes)) == 25
    return [item for down in strokes for item in (down, released)] + [battery]


def altgr_reports(released):
    letter_e = released[:3] + b"\x08" + released[4:]
    right_command = released[:1] + b"\x80" + released[2:]
    chord = right_command[:3] + b"\x25" + right_command[4:]
    return letter_e, released, right_command, chord, right_command, released
