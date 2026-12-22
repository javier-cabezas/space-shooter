#!/usr/bin/env python3
"""Portraits of the people in the story (docs/design/STORY.md), for the briefings, the debriefs and
the radio: `face_<name>`, 200 x 240 units each, in the painted style Javier picked.

A portrait is a list of layers from back to front, and paint() gives each its light: a gradient and
a soft highlight from the upper left, a dark edge on the lower right, and a thin rim in the colour
of the bar's lights behind.

  S(path, colour, depth)            a solid form; `depth` is how far its shading reaches, 0 for flat
  L(path, colour, width)            a line
  G(path, colour, opacity, blur)    a soft shadow
  Shift(dy) ... End                 the layers between are moved down, to sit a head on its neck
"""

import itertools
import os

W, H = 200, 240
SKIN_M = (134, 84, 58)   # Mags
SKIN_C = (226, 172, 146)  # Crabbe
SKIN_P = (232, 196, 168)  # Pell
SKIN_A = (98, 62, 46)    # Anselm
SKIN_D = (196, 142, 104)  # Dov

End = ("X",)


def hx(c, k=1.0):
    return "#%02x%02x%02x" % tuple(max(0, min(255, round(v * k))) for v in c)


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def S(d, c, k=8):
    return ("S", d, c, k)


def L(d, c, w=2):
    return ("L", d, c, w)


def G(d, c, o=0.4, b=4):
    return ("G", d, c, o, b)


def Shift(dy):
    return ("O", dy)


def ell(cx, cy, rx, ry=None):
    ry = ry or rx
    return "M%g %g a%g %g 0 1 0 %g 0 a%g %g 0 1 0 %g 0Z" % (cx - rx, cy, rx, ry, 2 * rx, rx, ry, -2 * rx)


def eye(cx, cy, w, iris, look=0.0, white=(238, 230, 218)):
    h = w * 0.5
    almond = "M%g %g Q%g %g %g %g Q%g %g %g %gZ" % (cx - w, cy + 1, cx, cy - h * 1.7, cx + w, cy, cx, cy + h * 1.5,
                                                    cx - w, cy + 1)
    return [S(almond, white, 0), S(ell(cx + look, cy - 0.3, w * 0.46), iris, 0),
            S(ell(cx + look, cy - 0.3, w * 0.2), (16, 12, 14), 0),
            S(ell(cx + look - w * 0.17, cy - w * 0.2, w * 0.13), (255, 255, 255), 0),
            L("M%g %g Q%g %g %g %g" % (cx - w - 1, cy + 1.5, cx, cy - h * 1.8, cx + w + 1, cy), (34, 20, 20), 2.2)]


def mags():
    sh=(40,100,104); ap=(196,128,62); wr=(224,122,44); gold=(240,190,84)
    e=[S("M2 290 C6 198 42 186 78 176 L122 176 C158 186 194 198 198 290Z",sh,12),
       S("M81 140 V180 Q100 198 119 180 V140Z",mix(SKIN_M,(40,16,20),.25),8),
       G("M78 146 Q100 172 122 146 L122 158 Q100 182 78 158Z",(20,6,14),.55,4),
       S("M66 180 L78 177 L86 208 H114 L122 177 L134 180 L128 290 H72Z",ap,8),
       L("M86 214 H114",mix(ap,(0,0,0),.35),1.6),
       S("M28 196 C38 188 50 184 60 181 L78 290 H34Z",(226,216,196),8),
       L("M38 193 L46 240 M50 186 L61 240",(178,70,58),2.4),
       Shift(7),S(ell(64,109,6,10),SKIN_M,3),S(ell(136,109,6,10),mix(SKIN_M,(0,0,0),.15),3),
       S("M66 88 C66 66 80 58 100 58 C120 58 134 66 134 88 C134 112 132 128 123 141 C116 151 109 157 100 157 C91 157 84 151 77 141 C68 128 66 112 66 88Z",SKIN_M,10),
       S("M65 86 C64 94 66 102 69 104 C72 98 72 92 78 82Z",(150,146,146),2),S("M135 86 C136 94 134 102 131 104 C128 98 128 92 122 82Z",(130,126,128),2),
       S("M84 36 C62 20 78 2 100 16 C120 0 142 14 118 36Z",mix(wr,(120,20,30),.12),7),
       S("M58 90 C50 52 72 28 100 27 C130 28 150 52 142 90 C126 71 76 71 58 90Z",wr,11),
       L("M62 78 C76 50 104 40 124 34 M64 84 C84 58 118 52 138 56 M86 33 C96 38 108 38 116 33",mix(wr,(90,20,20),.5),1.8),
       L("M70 60 l4 -5 M84 48 l5 -4 M104 60 l6 -2 M122 64 l6 1 M124 45 l5 2",(250,214,130),3),
       G("M80 112 Q86 118 94 112 M107 112 Q116 118 123 112",(50,18,16),.45,2),
       L("M74 97 Q83 90 94 95",(36,22,22),3.4),L("M107 92 Q117 84 127 92",(36,22,22),3.4)]
    e+=eye(85,105,8.5,(74,40,22),1)+eye(116,104,8.5,(74,40,22),1)
    e+=[L("M97 106 Q96 116 92 121 Q93 126 100 125.5 Q107 126 108 121",mix(SKIN_M,(30,8,10),.55),2),
        G("M103 104 Q108 114 109 122 L101 125 Z",(50,16,14),.4,2.5),
        L("M80 124 Q75 131 78 138 M121 122 Q127 129 124 137",mix(SKIN_M,(30,8,10),.4),1.5),
        S("M85 136 Q94 131 100 134 Q108 130 118 131 Q110 144 100 144 Q91 143 85 136Z",(160,66,62),2),
        L("M83 136 Q100 141 120 129",(60,20,24),1.8),
        L("M58 122 a7 7 0 1 0 10 0 M132 122 a7 7 0 1 0 10 0",gold,2.6),End]
    return e

def crabbe():
    navy=(44,56,92); red=(168,48,46); gold=(222,178,84); hair=(176,96,44); sk=SKIN_C
    e=[S("M4 290 C8 204 40 194 74 184 L126 184 C160 194 192 204 196 290Z",navy,12),
       S("M84 146 V188 Q100 200 116 188 V146Z",mix(sk,(90,30,40),.25),7),
       S("M80 176 Q100 190 120 176 L126 192 Q100 208 74 192Z",(230,226,216),4),
       S("M74 186 L98 206 L84 290 H60Z",red,5),S("M126 186 L102 206 L116 290 H140Z",red,5),
       S("M97 204 L103 204 L109 290 H91Z",(26,30,46),3),
       S("M16 206 C22 192 42 188 56 192 L54 204 C40 202 28 206 20 214Z",gold,4),S("M184 206 C178 192 158 188 144 192 L146 204 C160 202 172 206 180 214Z",gold,4),
       L("M22 214 v8 M28 210 v9 M34 208 v9 M40 206 v9 M46 205 v9 M160 206 v9 M166 208 v9 M172 210 v9 M178 214 v8",mix(gold,(90,40,0),.3),2.4),
       L("M150 206 Q152 212 153 217",(210,200,180),1.4),S("M147 217 L159 215 L164 236 L150 238Z",(236,226,196),3),L("M151 222 l7 -1 M152 227 l8 -1 M153 232 l5 -.7",(176,60,50),1.5),
       Shift(9),S("M62 96 C50 88 46 102 52 114 C56 122 64 122 68 118Z",sk,4),S("M138 96 C150 88 154 102 148 114 C144 122 136 122 132 118Z",mix(sk,(120,40,40),.15),4),
       S("M67 84 C67 70 80 64 100 64 C120 64 133 70 133 84 C133 108 131 126 124 140 C117 153 109 160 100 160 C91 160 83 153 76 140 C69 126 67 108 67 84Z",sk,10),
       S("M66 82 L66 108 Q71 104 72 90Z",hair,2),S("M134 82 L134 108 Q129 104 128 90Z",hair,2),
       G("M66 84 Q100 80 134 84 L134 98 Q100 106 66 98Z",(70,24,40),.5,4),
       G("M78 118 Q86 123 94 117 M106 117 Q114 123 122 118",(120,50,70),.6,2)]
    e+=eye(86,108,8.5,(86,124,140),2.5)+eye(114,108,8.5,(86,124,140),2.5)
    e+=[L("M76 101 Q84 94 93 93",hair,3.6),L("M124 101 Q116 94 107 93",hair,3.6),
        L("M79 117 Q86 120 92 117 M108 117 Q114 120 121 117",mix(sk,(120,40,60),.45),1.5),
        S("M95 106 C94 116 88 120 90 126 C93 131 107 131 110 126 C112 120 106 116 105 106Z",mix(sk,(214,90,80),.35),4),
        L("M92 149 Q100 145 108 149",(110,40,44),2.4),
        S("M100 131 C90 123 74 128 62 145 C78 147 92 146 100 138 C108 146 122 147 138 145 C126 128 110 123 100 131Z",hair,5),
        L("M74 138 Q84 132 94 133 M126 138 Q116 132 106 133",mix(hair,(255,220,160),.35),1.4),
        S("M44 62 C38 34 70 20 100 20 C130 20 162 34 156 62 L142 74 H58Z",navy,11),
        S("M57 62 Q100 54 143 62 L143 80 Q100 72 57 80Z",mix(navy,(0,0,0),.45),4),
        L("M58 78 Q100 70 142 78",gold,2.4),
        S("M54 80 Q100 70 146 80 Q144 94 100 92 Q56 94 54 80Z",(26,26,36),4),L("M66 83 Q90 78 110 79",(130,140,170),1.6),
        S("M100 36 L112 42 V54 Q108 62 100 66 Q92 62 88 54 V42Z",gold,4),L("M96 46 h8 M96 51 h8 M100 43 v14",(110,60,20),1.8),
        S("M139 92 C144 100 147 104 143 109 C139 113 133 109 135 103Z",(160,214,240),2),End]
    return e

def pell():
    sk = SKIN_P
    cardigan, shirt, hair = (112, 78, 66), (224, 220, 206), (226, 226, 224)
    crease = mix(sk, (120, 60, 50), 0.45)
    e = [S("M10 290 C14 210 46 196 80 187 L120 187 C154 196 186 210 190 290Z", cardigan, 12),
         S("M86 150 V190 Q100 202 114 190 V150Z", mix(sk, (90, 40, 40), 0.25), 6),
         S("M78 186 L100 204 L122 186 L132 290 H68Z", shirt, 5),
         S("M70 190 L90 290 H58 L52 200Z", mix(cardigan, (0, 0, 0), 0.12), 5),
         S("M130 190 L110 290 H142 L148 200Z", mix(cardigan, (0, 0, 0), 0.18), 5),
         S("M80 182 L99 200 L88 208 L72 192Z", (240, 238, 228), 3),
         S("M120 182 L101 200 L112 208 L128 192Z", (232, 228, 216), 3),
         S("M100 203 L80 194 V214Z", (52, 92, 88), 3), S("M100 203 L120 194 V214Z", (52, 92, 88), 3),
         S(ell(100, 204, 4.6), (66, 112, 106), 2),
         L("M100 222 h.1 M100 236 h.1", (90, 80, 70), 3.4),
         # a bottle he has never opened, the wax still on it
         S("M160 240 V188 C160 180 167 178 167 170 V150 H177 V170 C177 178 184 180 184 188 V240Z", (40, 74, 56), 5),
         S("M165 146 H179 V160 Q176 166 174 161 Q171 168 168 161 Q166 163 165 160Z", (176, 44, 44), 3),
         S("M161 198 H183 V224 H161Z", (226, 210, 170), 2), L("M165 205 h14 M165 211 h10 M165 217 h12", (120, 96, 70), 1.6),
         Shift(10),
         S("M64 100 C52 92 49 106 54 118 C58 126 64 124 68 119Z", sk, 4),
         S("M136 100 C148 92 151 106 146 118 C142 126 136 124 132 119Z", mix(sk, (120, 50, 40), 0.15), 4),
         S("M66 84 C50 78 48 92 54 98 C48 102 54 112 66 106Z", hair, 4),
         S("M134 84 C150 78 152 92 146 98 C152 102 146 112 134 106Z", mix(hair, (90, 90, 110), 0.2), 4),
         S("M68 88 C66 62 80 48 100 48 C120 48 134 62 132 88 C132 112 130 124 122 138 C115 150 108 157 100 157 "
           "C92 157 85 150 78 138 C70 124 68 112 68 88Z", sk, 10),
         L("M80 70 Q100 64 120 70 M83 77 Q100 72 117 77", mix(sk, (120, 60, 50), 0.28), 1.5),
         L("M92 50 Q98 42 106 47 M98 49 Q106 40 112 48", hair, 1.6),
         G("M76 112 Q85 119 94 112 M106 112 Q115 119 124 112", (120, 60, 70), 0.5, 2),
         L("M73 95 Q82 88 94 93", (236, 234, 230), 4.2), L("M106 93 Q118 87 127 94", (222, 220, 220), 4.2)]
    e += eye(85, 105, 7.6, (96, 118, 128), 0.6) + eye(115, 105, 7.6, (96, 118, 128), 0.6)
    e += [L("M98 104 Q96 118 92 123 Q95 128 101 127.5 Q107 128 108 123", crease, 2),
          G("M103 104 Q108 116 109 124 L101 127Z", (120, 60, 50), 0.35, 2.5),
          L("M78 122 Q74 130 78 138 M122 122 Q126 130 122 138 M84 143 Q82 147 85 150", crease, 1.5),
          S("M88 139 Q94 136 100 138 Q106 136 113 138 Q108 144 100 144 Q92 144 88 139Z", (190, 118, 106), 2),
          L("M86 139 Q100 141 114 137", (110, 54, 50), 1.7),
          # half-moon glasses, low on the nose
          L("M72 110 H96 C96 122 90 126 84 126 C78 126 72 122 72 110Z M104 110 H128 C128 122 122 126 116 126 "
            "C110 126 104 122 104 110Z M96 111 Q100 108 104 111 M72 111 L64 106 M128 111 L136 106", (206, 168, 92), 2),
          L("M76 114 L82 121 M108 114 L114 121", (255, 255, 255), 1.4),
          End]
    return e


def anselm():
    sk = SKIN_A
    coat, trim, beard = (62, 40, 66), (206, 164, 82), (150, 146, 146)
    crease = mix(sk, (20, 6, 10), 0.5)
    e = [S("M-6 290 C-4 200 36 186 74 176 L126 176 C164 186 204 200 206 290Z", coat, 13),
         S("M76 146 V184 Q100 202 124 184 V146Z", mix(sk, (20, 8, 16), 0.3), 8),
         S("M78 176 Q100 200 122 176 L130 192 L112 290 H88 L70 192Z", (232, 226, 214), 4),
         S("M72 178 L94 214 L84 290 H50 L44 194Z", mix(coat, (110, 70, 110), 0.25), 6),
         S("M128 178 L106 214 L116 290 H150 L156 194Z", mix(coat, (110, 70, 110), 0.15), 6),
         L("M72 180 L94 214 L86 268 M128 180 L106 214 L114 268", trim, 2),
         S("M100 199 L78 189 V211Z", (156, 40, 48), 3), S("M100 199 L122 189 V211Z", (156, 40, 48), 3),
         S(ell(100, 200, 5), (186, 56, 60), 2),
         L("M34 214 h.1 M34 232 h.1 M166 214 h.1", trim, 7),
         # the folder of forms he could not bring himself to throw away
         S("M140 206 L186 198 L194 290 H146Z", (206, 170, 110), 5), S("M145 202 L181 196 L183 206 L146 212Z", (240, 234, 218), 2),
         L("M152 224 l28 -4 M153 232 l20 -3", (130, 92, 50), 1.8),
         Shift(6),
         S("M58 98 C46 92 44 106 49 116 C53 124 60 122 63 118Z", sk, 4),
         S("M142 98 C154 92 156 106 151 116 C147 124 140 122 137 118Z", mix(sk, (0, 0, 0), 0.15), 4),
         S("M60 88 C58 58 76 42 100 42 C124 42 142 58 140 88 C140 116 138 132 128 146 C119 156 110 161 100 161 "
           "C90 161 81 156 72 146 C62 132 60 116 60 88Z", sk, 12),
         G("M74 62 Q84 50 98 50", (255, 220, 180), 0.35, 4),
         S("M62 108 C64 116 70 122 78 124 C84 118 92 122 100 122 C108 122 116 118 122 124 C130 122 136 116 138 108 "
           "C141 132 134 150 122 159 C114 165 86 165 78 159 C66 150 59 132 62 108Z", beard, 8),
         L("M72 134 l3 8 M82 148 l2 8 M100 152 v8 M117 148 l-2 8 M128 134 l-3 8", mix(beard, (255, 255, 255), 0.4), 1.4),
         G("M72 112 Q84 119 95 112 M105 112 Q116 119 128 112", (20, 6, 8), 0.45, 2),
         L("M70 93 Q80 89 93 93", (120, 116, 116), 4.4), L("M107 93 Q120 89 130 93", (108, 104, 106), 4.4),
         L("M80 74 Q100 70 120 74", crease, 1.4)]
    e += eye(83, 105, 8.6, (58, 34, 22), 0) + eye(117, 105, 8.6, (58, 34, 22), 0)
    e += [S("M93 104 C93 114 86 118 88 124 C92 130 108 130 112 124 C114 118 107 114 107 104Z", mix(sk, (150, 80, 60), 0.2), 4),
          L("M89 124 Q92 128 96 126 M111 124 Q108 128 104 126", crease, 1.6),
          S("M82 138 Q91 133 100 136 Q109 133 118 138 Q110 146 100 146 Q90 146 82 138Z", (136, 72, 64), 2),
          L("M81 138 Q100 143 119 138", (44, 16, 18), 1.8),
          End]
    return e


def dov():
    sk = SKIN_D
    jacket, fur, hair = (92, 74, 50), (206, 184, 146), (66, 58, 60)
    crease = mix(sk, (90, 30, 24), 0.45)
    e = [S("M4 290 C8 206 40 192 76 182 L124 182 C160 192 192 206 196 290Z", jacket, 12),
         S("M82 146 V186 Q100 200 118 186 V146Z", mix(sk, (80, 30, 30), 0.28), 7),
         S("M80 180 Q100 198 120 180 L126 290 H74Z", (54, 84, 96), 5),
         S("M78 176 C60 178 44 190 40 206 C48 212 54 208 58 214 C64 214 68 222 76 222 C84 214 90 208 93 200 C86 194 80 186 78 176Z",
           fur, 7),
         S("M122 176 C140 178 156 190 160 206 C152 212 146 208 142 214 C136 214 132 222 124 222 C116 214 110 208 107 200 "
           "C114 194 120 186 122 176Z", mix(fur, (60, 40, 40), 0.15), 7),
         L("M52 200 l6 5 M64 194 l4 7 M74 206 l5 4 M148 200 l-6 5 M136 194 l-4 7", mix(fur, (90, 60, 40), 0.4), 1.8),
         # favours owed, scratched on something solid
         S("M130 210 L172 203 L177 236 L135 243Z", (128, 136, 144), 4),
         L("M140 217 v11 M145 216 v11 M150 215 v11 M155 214 v11 M137 226 L159 215 M165 213 v11", (40, 44, 52), 1.8),
         L("M44 236 h26 M44 244 h20", mix(jacket, (0, 0, 0), 0.45), 2),
         Shift(6),
         S("M64 100 C52 92 50 106 55 117 C59 124 64 122 68 118Z", sk, 4),
         S("M136 100 C148 92 150 106 145 117 C141 124 136 122 132 118Z", mix(sk, (90, 30, 30), 0.15), 4),
         L("M58 118 a4 4 0 1 0 4 4", (232, 190, 92), 2.4),
         S("M67 86 C66 62 80 52 100 52 C120 52 134 62 133 86 C133 110 132 126 124 141 C117 152 109 158 100 158 "
           "C91 158 83 152 76 141 C68 126 67 110 67 86Z", sk, 10),
         S("M64 100 C58 66 68 36 102 34 C134 34 144 62 137 100 C134 92 134 80 128 70 C112 74 88 72 76 66 C69 76 68 90 64 100Z",
           hair, 9),
         L("M78 62 C82 48 96 42 110 42 M92 66 C98 52 110 48 122 50 M112 68 C118 60 124 58 130 62", (150, 142, 146), 1.8),
         # tinted glasses pushed up
         S("M70 58 C78 52 92 52 97 58 C96 68 90 73 83 73 C75 73 70 67 70 58Z", (196, 96, 44), 3),
         S("M103 58 C109 52 122 52 130 58 C130 67 125 73 117 73 C110 73 104 68 103 58Z", (182, 84, 40), 3),
         L("M70 58 C78 52 92 52 97 58 C96 68 90 73 83 73 C75 73 70 67 70 58Z M103 58 C109 52 122 52 130 58 C130 67 125 73 117 73 "
           "C110 73 104 68 103 58Z M97 59 Q100 56 103 59", (226, 190, 110), 1.8),
         L("M76 60 l6 7 M109 60 l6 7", (255, 226, 190), 1.6),
         S("M74 126 C80 122 90 126 100 125 C110 126 120 122 126 126 C126 142 116 156 100 158 C84 156 74 142 74 126Z",
           mix(sk, hair, 0.35), 4),
         G("M76 112 Q85 118 94 112 M106 112 Q115 118 124 112", (90, 30, 30), 0.45, 2),
         L("M73 96 Q82 90 95 97", hair, 4), L("M105 95 Q118 86 128 93", hair, 4)]
    e += eye(85, 106, 8, (60, 70, 44), 2.4) + eye(115, 105, 8, (60, 70, 44), 2.4)
    e += [L("M97 106 Q97 116 90 122 Q92 128 100 126.500 Q109 128 110 122", crease, 2),
          G("M103 104 Q109 114 111 122 L101 126Z", (90, 30, 24), 0.4, 2.5),
          S("M80 133 C88 125 96 128 100 130 C105 128 113 125 121 132 C113 135 107 134 100 134 C93 134 87 136 80 133Z", hair, 2),
          S("M94 147 Q100 145 106 147 L104 158 Q100 160 96 158Z", hair, 2),
          S("M87 137 Q94 135 100 137 Q107 135 116 134 Q110 144 100 143 Q92 143 87 137Z", (164, 84, 72), 2),
          L("M85 137 Q100 141 118 132", (74, 26, 26), 1.7),
          L("M112 137 L134 146", (232, 208, 160), 2),
          End]
    return e


CAST = {"mags": mags, "pell": pell, "anselm": anselm, "dov": dov, "crabbe": crabbe}
LIGHTS = {"mags": (196, 104, 48), "pell": (70, 110, 96), "anselm": (120, 60, 110), "dov": (150, 116, 44),
          "crabbe": (150, 44, 48)}


def doc(defs, body):
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d"><defs>%s</defs>%s</svg>'
            % (W, H, W, H, "".join(defs), "".join(body)))


ROUND = 'fill="none" stroke-linecap="round" stroke-linejoin="round"'
ALL = 'x="-40" y="-40" width="280" height="360"'
BLURS = (2, 3, 4, 5, 6, 8, 10)


def blur_defs():
    return ['<filter id="f1" filterUnits="userSpaceOnUse" x="-60" y="-60" width="320" height="400"><feGaussianBlur stdDeviation="1.1"/></filter>'] + [
        '<filter id="f%d" filterUnits="userSpaceOnUse" x="-60" y="-60" width="320" height="400">'
        '<feGaussianBlur stdDeviation="%d"/></filter>' % (s, s) for s in BLURS]


def nearest(k):
    return min(BLURS, key=lambda s: abs(s - k))


def paint(layers, light):
    ids = itertools.count()
    defs = blur_defs()

    def edge(d, dx, dy):
        """What `d` leaves uncovered when it is moved by (dx, dy): its edge on the other side."""
        i = next(ids)
        defs.append('<mask id="m%d" maskUnits="userSpaceOnUse" x="-50" y="-50" width="300" height="380">'
                    '<rect x="-50" y="-50" width="300" height="380" fill="#fff"/>'
                    '<path d="%s" fill="#000" transform="translate(%g %g)"/></mask>' % (i, d, dx, dy))
        return i

    defs.append('<radialGradient id="bg" cx=".28" cy=".25" r=".95"><stop offset="0" stop-color="%s"/>'
                '<stop offset=".55" stop-color="%s"/><stop offset="1" stop-color="#07080f"/></radialGradient>'
                % (hx(mix(light, (20, 20, 30), 0.35)), hx(mix(light, (12, 14, 26), 0.78))))
    b = ['<rect width="200" height="240" fill="url(#bg)"/>']
    for x, y, r, c in ((30, 60, 14, (255, 170, 90)), (172, 44, 18, (255, 96, 84)), (160, 96, 9, (90, 190, 200)),
                       (22, 120, 8, (255, 200, 120)), (182, 150, 12, (255, 170, 90))):
        b.append('<circle cx="%d" cy="%d" r="%d" fill="%s" opacity=".22" filter="url(#f3)"/>' % (x, y, r, hx(c)))
    for e in layers:
        if e[0] == "O":
            b.append('<g transform="translate(0 %d)">' % e[1])
        elif e[0] == "X":
            b.append("</g>")
        elif e[0] == "S":
            _, d, c, k = e
            if not k:
                b.append('<path d="%s" fill="%s"/>' % (d, hx(mix(c, (60, 40, 50), 0.12))))
                continue
            i = next(ids)
            defs.append('<clipPath id="c%d"><path d="%s"/></clipPath>' % (i, d))
            defs.append('<linearGradient id="g%d" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="%s"/>'
                        '<stop offset=".45" stop-color="%s"/><stop offset="1" stop-color="%s"/></linearGradient>'
                        % (i, hx(mix(c, (255, 226, 190), 0.22)), hx(c, 0.92), hx(mix(c, (16, 10, 34), 0.55))))
            shade, shine, rim = edge(d, -k * 0.9, -k * 0.7), edge(d, k * 0.5, k * 0.5), edge(d, -1.6, -0.3)
            b.append('<path d="%s" fill="#05040c" opacity=".5" transform="translate(1.6 2.6)" filter="url(#f2)"/>' % d)
            b.append('<path d="%s" fill="url(#g%d)"/>' % (d, i))
            b.append('<g clip-path="url(#c%d)">' % i)
            for blur, col, opacity, m in ((nearest(k * 0.6), "#120820", 0.62, shade),
                                          (nearest(min(k * 0.3, 5)), "#ffdcaa", 0.42, shine),
                                          (1, hx(mix(light, (255, 120, 96), 0.6)), 0.5, rim)):
                b.append('<g filter="url(#f%d)"><rect %s fill="%s" opacity="%g" mask="url(#m%d)"/></g>'
                         % (blur, ALL, col, opacity, m))
            b.append("</g>")
        elif e[0] == "L":
            _, d, c, w = e
            b.append('<path d="%s" %s stroke="#0a0510" stroke-width="%g" opacity=".35" filter="url(#f1)"/>' % (d, ROUND, w + 1.6))
            b.append('<path d="%s" %s stroke="%s" stroke-width="%g"/>' % (d, ROUND, hx(mix(c, (40, 24, 40), 0.15)), w * 0.92))
        else:
            _, d, c, o, blur = e
            how = 'fill="%s"' % hx(c) if "Z" in d else 'fill="none" stroke="%s" stroke-width="5"' % hx(c)
            b.append('<path d="%s" %s opacity="%g" filter="url(#f%d)"/>' % (d, how, o, nearest(blur)))
    b.append('<rect width="200" height="240" fill="none" stroke="#000" stroke-width="26" opacity=".45" filter="url(#f10)"/>')
    return doc(defs, b)


def hold_screen():
    """The Tally, whichever office is calling: a set on the bar with its seal, a voice and no face."""
    defs = blur_defs()
    defs.append('<linearGradient id="case" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#8a8f96"/>'
                '<stop offset=".5" stop-color="#4c525c"/><stop offset="1" stop-color="#20242c"/></linearGradient>')
    defs.append('<radialGradient id="tube" cx=".45" cy=".4" r=".8"><stop offset="0" stop-color="#5a1518"/>'
                '<stop offset=".6" stop-color="#2a0a10"/><stop offset="1" stop-color="#0c0408"/></radialGradient>')
    defs.append('<radialGradient id="bg" cx=".3" cy=".25" r=".95"><stop offset="0" stop-color="#3a2430"/>'
                '<stop offset="1" stop-color="#07080f"/></radialGradient>')
    red, pale = "#ff5a4e", "#ffd2c4"
    b = ['<rect width="200" height="240" fill="url(#bg)"/>',
         '<path d="M70 40 L48 8 M130 40 L156 4" stroke="#6c727c" stroke-width="4" stroke-linecap="round"/>',
         '<circle cx="48" cy="8" r="4" fill="#9aa0a8"/><circle cx="156" cy="4" r="4" fill="#9aa0a8"/>',
         '<rect x="17" y="41" width="170" height="164" rx="20" fill="#000" opacity=".6" filter="url(#f6)"/>',
         '<rect x="14" y="36" width="172" height="164" rx="20" fill="url(#case)"/>',
         '<path d="M22 54 Q24 42 38 42 H150" stroke="#d4d8dc" stroke-width="2" fill="none" opacity=".7"/>',
         '<rect x="26" y="48" width="148" height="122" rx="18" fill="#0a0a10"/>',
         '<rect x="31" y="53" width="138" height="112" rx="15" fill="url(#tube)"/>']
    seal = "M100 62 L122 70 V88 Q120 104 100 112 Q80 104 78 88 V70Z M90 78 H110 M90 86 H110 M100 72 V102"
    heights = (6, 12, 22, 14, 30, 38, 20, 32, 16, 24, 10, 18, 8)
    wave = " ".join("M%g %g V%g" % (46 + i * 9, 138 - v / 2, 138 + v / 2) for i, v in enumerate(heights))
    for d, w in ((seal, 2.6), (wave, 4)):
        b.append('<path d="%s" %s stroke="%s" stroke-width="%g" opacity=".7" filter="url(#f4)"/>' % (d, ROUND, red, w + 3))
        b.append('<path d="%s" %s stroke="%s" stroke-width="%g"/>' % (d, ROUND, red, w))
        b.append('<path d="%s" %s stroke="%s" stroke-width="%g" opacity=".8"/>' % (d, ROUND, pale, w * 0.4))
    b.append('<g stroke="#000" stroke-width="1" opacity=".3">%s</g>'
             % "".join('<path d="M31 %g H169"/>' % y for y in range(55, 165, 3)))
    b.append('<path d="M40 62 Q60 54 92 56 L60 120 Q42 110 40 62Z" fill="#fff" opacity=".06"/>')
    b.append('<circle cx="44" cy="184" r="7" fill="#262a32"/><circle cx="66" cy="184" r="7" fill="#262a32"/>'
             '<path d="M44 184 l3 -5 M66 184 l-4 -4" stroke="#aab0b8" stroke-width="2" stroke-linecap="round"/>'
             '<circle cx="164" cy="184" r="8" fill="#ff5a4e" opacity=".5" filter="url(#f4)"/><circle cx="164" cy="184" r="4" fill="#ff8a78"/>'
             '<path d="M96 180 H146 M96 185 H146 M96 190 H146" stroke="#1c2028" stroke-width="2.4"/>')
    b.append('<rect y="206" width="200" height="34" fill="#3a2418"/><rect y="206" width="200" height="3" fill="#8a5a36"/>'
             '<rect x="22" y="200" width="156" height="8" fill="#0a0a10" opacity=".8"/>')
    b.append('<rect width="200" height="240" fill="none" stroke="#000" stroke-width="26" opacity=".45" filter="url(#f10)"/>')
    return doc(defs, b)


def all_portraits():
    faces = {"face_" + name: paint(layers(), LIGHTS[name]) for name, layers in CAST.items()}
    faces["face_tally"] = hold_screen()
    return faces


if __name__ == "__main__":
    out_dir = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                            "..", "..", "assets", "src", "sprites"))
    for sprite, text in all_portraits().items():
        with open(os.path.join(out_dir, sprite + ".svg"), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
