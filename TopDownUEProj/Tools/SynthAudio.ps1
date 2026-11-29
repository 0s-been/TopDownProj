# 게임 효과음/BGM 절차적 합성 (22050Hz, 16-bit, mono WAV)
# 스타일: 낮은 톤의 묵직한 다크 판타지 사운드. 짧은 전자음 대신 저음 충격, 무거운 바람, 금속 울림, 잔향을 쓴다.
param([string]$OutDir)
New-Item -ItemType Directory -Force $OutDir | Out-Null

Add-Type -TypeDefinition @'
using System;
using System.IO;
public static class Synth
{
    public const int Rate = 22050;
    static Random Rng = new Random(12345);

    public static float[] Buf(double seconds) { return new float[(int)(seconds * Rate)]; }

    static double Env(double t, double attack, double decayPow)
    {
        return t < attack ? t / attack : Math.Pow(Math.Max(0, 1 - (t - attack) / (1 - attack)), decayPow);
    }

    // 사인파: 시작 주파수 -> 끝 주파수 (지수 보간). 저음 충격(쿵)은 높은 데서 낮게 떨어뜨린다.
    public static void Tone(float[] b, double start, double dur, double f0, double f1, double amp, double attack, double decayPow)
    {
        int s0 = (int)(start * Rate), n = (int)(dur * Rate);
        double phase = 0;
        for (int i = 0; i < n && s0 + i < b.Length; i++)
        {
            double t = (double)i / n;
            double f = f0 * Math.Pow(f1 / f0, t);
            phase += 2 * Math.PI * f / Rate;
            b[s0 + i] += (float)(Math.Sin(phase) * amp * Env(t, attack, decayPow));
        }
    }

    // 노이즈 + 2차 저역 통과(차단 주파수 c0 -> c1). 2단이라 1단보다 어둡고 둔탁하다.
    public static void Noise(float[] b, double start, double dur, double c0, double c1, double amp, double attack, double decayPow)
    {
        int s0 = (int)(start * Rate), n = (int)(dur * Rate);
        double y1 = 0, y2 = 0;
        for (int i = 0; i < n && s0 + i < b.Length; i++)
        {
            double t = (double)i / n;
            double cut = c0 + (c1 - c0) * t;
            double a = 1 - Math.Exp(-2 * Math.PI * cut / Rate);
            double x = Rng.NextDouble() * 2 - 1;
            y1 += a * (x - y1);
            y2 += a * (y1 - y2);
            b[s0 + i] += (float)(y2 * amp * 1.6 * Env(t, attack, decayPow));
        }
    }

    // 금속 울림: 비배음(inharmonic) 부분음을 지수 감쇠로 겹친다. 칼날·종·쇠붙이 소리.
    public static void Metal(float[] b, double start, double dur, double f, double amp, double decay)
    {
        double[] ratios = { 1.0, 1.593, 2.135, 2.653, 3.506, 4.21 };
        double[] gains = { 1.0, 0.6, 0.45, 0.3, 0.2, 0.12 };
        int s0 = (int)(start * Rate), n = (int)(dur * Rate);
        for (int k = 0; k < ratios.Length; k++)
        {
            double fk = f * ratios[k];
            double dk = decay * (1.0 - 0.1 * k);
            for (int i = 0; i < n && s0 + i < b.Length; i++)
            {
                double t = (double)i / Rate;
                double env = Math.Min(1.0, t / 0.003) * Math.Exp(-t / dk);
                b[s0 + i] += (float)(Math.Sin(2 * Math.PI * fk * t) * amp * gains[k] * env);
            }
        }
    }

    // 주기 사인(BGM용): 절대 시간 기준 위상이라 루프 길이에 정수 주기면 이음매가 없다.
    public static void Pad(float[] b, double f, double amp, double lfoHz, double lfoPhase, double loopLen)
    {
        // 루프 길이까지만 쓴다. 뒤쪽 여유 구간은 잔향·종 여운용이라, 여기에 쓰면 Fold 때 앞부분이 두 배로 커진다.
        int n = Math.Min(b.Length, (int)(loopLen * Rate));
        for (int i = 0; i < n; i++)
        {
            double t = (double)i / Rate;
            double env = 0.5 + 0.5 * Math.Cos(2 * Math.PI * (t / loopLen * lfoHz + lfoPhase));
            double v = Math.Sin(2 * Math.PI * f * t) + 0.25 * Math.Sin(2 * Math.PI * f * 2 * t) + 0.1 * Math.Sin(2 * Math.PI * f * 3 * t);
            b[i] += (float)(v * amp * env);
        }
    }

    // 현을 튕긴 소리(류트풍): 배음마다 감쇠가 달라 높은 배음이 먼저 사라진다
    public static void Pluck(float[] b, double start, double f, double amp, double decay)
    {
        int s0 = (int)(start * Rate), n = (int)(decay * 6 * Rate);
        for (int k = 1; k <= 6; k++)
        {
            double g = amp / Math.Pow(k, 1.4), dk = decay / (0.6 + 0.4 * k);
            // 시작이 0보다 조금 앞이면(사람 손 같은 어긋남) 0 이전 표본은 건너뛴다
            for (int i = Math.Max(0, -s0); i < n && s0 + i < b.Length; i++)
            {
                double t = (double)i / Rate;
                double env = Math.Min(1.0, t / 0.004) * Math.Exp(-t / dk);
                b[s0 + i] += (float)(Math.Sin(2 * Math.PI * f * k * t) * g * env);
            }
        }
    }

    // 오르골·글로켄 같은 맑은 종소리: 정수배 부분음(1,2,3) + 살짝 비배음(4.16) 하나, 높은 부분음일수록 빨리 사라진다
    public static void Bell(float[] b, double start, double f, double amp, double decay)
    {
        double[] ratios = { 1.0, 2.0, 3.0, 4.16 };
        double[] gains = { 1.0, 0.32, 0.1, 0.07 };
        int s0 = (int)(start * Rate), n = (int)(decay * 5 * Rate);
        for (int k = 0; k < ratios.Length; k++)
        {
            double dk = decay / (1.0 + 0.8 * k);
            for (int i = Math.Max(0, -s0); i < n && s0 + i < b.Length; i++)
            {
                double t = (double)i / Rate;
                double env = Math.Min(1.0, t / 0.002) * Math.Exp(-t / dk);
                b[s0 + i] += (float)(Math.Sin(2 * Math.PI * f * ratios[k] * t) * amp * gains[k] * env);
            }
        }
    }

    // 부드러운 지속음(플루트·패드): 사인 + 약한 2·3배음, 비브라토(지연 시작), 선형 어택·릴리스
    public static void Soft(float[] b, double start, double dur, double f, double amp, double attack, double release, double vibDepth, double breath)
    {
        int s0 = (int)(start * Rate), n = (int)((dur + release) * Rate);
        double phase = 0, y = 0;
        for (int i = Math.Max(0, -s0); i < n && s0 + i < b.Length; i++)
        {
            double t = (double)i / Rate;
            double env = t < attack ? t / attack : (t < dur ? 1.0 : Math.Max(0, 1 - (t - dur) / release));
            double vib = 1 + vibDepth * Math.Min(1.0, Math.Max(0, (t - 0.18) / 0.3)) * Math.Sin(2 * Math.PI * 5.2 * t);
            phase += 2 * Math.PI * f * vib / Rate;
            double v = Math.Sin(phase) + 0.22 * Math.Sin(2 * phase) + 0.07 * Math.Sin(3 * phase);
            // 숨소리: 낮게 거른 노이즈를 아주 조금
            y += 0.2 * ((Rng.NextDouble() * 2 - 1) - y);
            b[s0 + i] += (float)((v + breath * y * 6) * amp * env);
        }
    }

    // 잔향: 슈뢰더 리버브 (감쇠가 있는 콤 필터 4개 + 올패스 2개). Mix = 젖은 소리 비율, Room = 길이(0~1)
    public static float[] Reverb(float[] dry, double mix, double room)
    {
        int[] combDelays = { 1116, 1188, 1277, 1356 };
        int[] apDelays = { 556, 441 };
        float[] wet = new float[dry.Length];
        double fb = 0.70 + 0.26 * room, damp = 0.35;
        foreach (int d0 in combDelays)
        {
            int d = (int)(d0 * Rate / 44100.0);
            float[] line = new float[d]; int idx = 0; double lp = 0;
            for (int i = 0; i < dry.Length; i++)
            {
                double outv = line[idx];
                lp = outv * (1 - damp) + lp * damp;
                line[idx] = (float)(dry[i] + lp * fb);
                idx = (idx + 1) % d;
                wet[i] += (float)(outv * 0.25);
            }
        }
        foreach (int d0 in apDelays)
        {
            int d = (int)(d0 * Rate / 44100.0);
            float[] line = new float[d]; int idx = 0;
            for (int i = 0; i < wet.Length; i++)
            {
                double bufv = line[idx];
                double input = wet[i];
                double outv = -input + bufv;
                line[idx] = (float)(input + bufv * 0.5);
                idx = (idx + 1) % d;
                wet[i] = (float)outv;
            }
        }
        float[] o = new float[dry.Length];
        for (int i = 0; i < dry.Length; i++) o[i] = (float)(dry[i] + wet[i] * mix);
        return o;
    }

    // 루프용: 앞쪽 Len초 뒤로 넘친 꼬리(잔향, 종소리 여운)를 처음으로 접어 넣는다.
    public static float[] Fold(float[] b, double loopLen)
    {
        int n = (int)(loopLen * Rate);
        float[] o = new float[n];
        for (int i = 0; i < b.Length; i++) o[i % n] += b[i];
        return o;
    }

    public static void Write(string path, float[] b, double peak)
    {
        double max = 1e-6;
        foreach (var v in b) max = Math.Max(max, Math.Abs(v));
        double gain = peak / max;
        // 끝 5ms를 줄여 딱 끊기는 클릭을 없앤다 (루프 BGM에는 쓰지 않는다)
        using (var fs = new FileStream(path, FileMode.Create))
        using (var w = new BinaryWriter(fs))
        {
            int dataLen = b.Length * 2;
            w.Write(new char[] { 'R', 'I', 'F', 'F' }); w.Write(36 + dataLen);
            w.Write(new char[] { 'W', 'A', 'V', 'E' });
            w.Write(new char[] { 'f', 'm', 't', ' ' }); w.Write(16); w.Write((short)1); w.Write((short)1);
            w.Write(Rate); w.Write(Rate * 2); w.Write((short)2); w.Write((short)16);
            w.Write(new char[] { 'd', 'a', 't', 'a' }); w.Write(dataLen);
            foreach (var v in b)
            {
                double s = Math.Max(-1, Math.Min(1, v * gain));
                w.Write((short)(s * 32767));
            }
        }
    }

    public static void FadeTail(float[] b, double seconds)
    {
        int n = Math.Min(b.Length, (int)(seconds * Rate));
        for (int i = 0; i < n; i++) b[b.Length - 1 - i] *= (float)((double)i / n);
    }
}
'@

# 야외(초원) 공간감: 동굴처럼 길게 울리지 않도록 잔향을 짧고 약하게 한다.
# 소리마다 적어 둔 Mix/Room 값(실내 기준)에 이 비율을 곱해서, 소리 사이의 상대적인 차이는 그대로 둔다.
$OutdoorMix = 0.28
$OutdoorRoomMax = 0.22
function Save($name, $buf, $peak = 0.8, $mix = 0.35, $room = 0.5) {
    $o = [Synth]::Reverb($buf, $mix * $OutdoorMix, [Math]::Min($room, $OutdoorRoomMax))
    [Synth]::FadeTail($o, 0.02)
    [Synth]::Write((Join-Path $OutDir "$name.wav"), $o, $peak)
}

# ---- 플레이어 근접 ----
# 근접 1·2타: 묵직한 대검이 공기를 가르는 소리 — 낮게 부풀었다 빠지는 "후웅"(낮은 대역 바람이 가운데에서 가장 크고 밝다)
#  + 칼날이 지나가는 가운데에만 짧게 얹히는 바람 가르는 "쉭" + 무게를 주는 아주 낮은 몸통 울림
$b = [Synth]::Buf(0.7)
[Synth]::Noise($b, 0, 0.42, 180, 900, 1.0, 0.55, 1.5)              # 후웅 (낮게 부풀며 밝아짐)
[Synth]::Noise($b, 0.12, 0.16, 1800, 3200, 0.35, 0.5, 2.0)         # 가르는 쉭 (가운데)
[Synth]::Tone($b, 0.05, 0.35, 70, 45, 0.45, 0.45, 1.6)              # 묵직한 몸통
Save 'SW_Melee' $b 0.75 0.3 0.4
# 3타 회전 베기: 대검을 한 바퀴 휘두르는 길고 무거운 "후우웅" 두 겹 + 가르는 쉭 두 번 + 낮은 울림
$b = [Synth]::Buf(1.0)
[Synth]::Noise($b, 0, 0.36, 170, 850, 1.0, 0.55, 1.4)
[Synth]::Noise($b, 0.2, 0.4, 160, 800, 1.0, 0.5, 1.6)
[Synth]::Noise($b, 0.12, 0.14, 1800, 3000, 0.3, 0.5, 2.0)
[Synth]::Noise($b, 0.34, 0.16, 1700, 2800, 0.3, 0.5, 2.0)
[Synth]::Tone($b, 0.05, 0.6, 65, 40, 0.5, 0.4, 1.4)
Save 'SW_SpinSlash' $b 0.8 0.35 0.5
# 차징 중 루프: 낮은 "우우웅" — 55/110/82.5Hz 웅웅음이 서로 엇갈려 부풀었다 줄어든다(2초 루프, 한 번에 한 번 크게 부풂).
# 모든 주파수가 2초에 정수 주기라 이음매 없이 반복된다(잔향을 넣지 않는 이유도 이음매 때문). 게임에서 차징이 찰수록 음높이를 올린다.
$b = [Synth]::Buf(2.0)
[Synth]::Pad($b, 55.0, 0.5, 1, 0.0, 2.0)
[Synth]::Pad($b, 110.0, 0.28, 1, 0.5, 2.0)
[Synth]::Pad($b, 82.5, 0.18, 2, 0.25, 2.0)
[Synth]::Write((Join-Path $OutDir 'SW_ChargeHum.wav'), $b, 0.55)
# 차징 완료: 에너지가 꽉 찬 하이톤 "핑" (위로 살짝 올라가는 맑은 음 + 반짝임, 짧게)
$b = [Synth]::Buf(0.6)
[Synth]::Noise($b, 0, 0.03, 9000, 7000, 0.25, 0.05, 2.0)          # 반짝
[Synth]::Tone($b, 0, 0.35, 2100, 2600, 0.9, 0.01, 2.2)            # 핑 (상승)
[Synth]::Tone($b, 0, 0.3, 3150, 3900, 0.35, 0.01, 2.5)            # 배음
[Synth]::Tone($b, 0.05, 0.3, 2750, 3300, 0.4, 0.01, 2.5)          # 겹친 두 번째 핑 (반짝이는 느낌)
Save 'SW_ChargeReady' $b 0.5 0.2 0.3
# 돌이 깨지는 소리: 날카로운 균열음(짧은 고역 노이즈) + 돌덩이가 떨어지는 둔한 "쿡"(짧은 저음) + 자잘한 돌가루
# Count번을 Spread초 안에 흩뿌린다. 뒤로 갈수록 작아진다. (고정된 의사 난수라 매번 같은 소리)
function Add-StoneBreak($b, $start, $count, $spread, $amp) {
    for ($k = 0; $k -lt $count; $k++) {
        $r = (($k * 7919) % 97) / 97.0
        $t = $start + $spread * ($k / [double]$count) + 0.03 * $r
        $a = $amp * (1.0 - 0.6 * $k / [double]$count)
        [Synth]::Noise($b, $t, 0.012, 7500, 4000, 0.9 * $a, 0.05, 1.5)                  # 쩍
        [Synth]::Tone($b, $t + 0.004, 0.06, 260 + 160 * $r, 110 + 40 * $r, 0.55 * $a, 0.02, 2.5)   # 쿡
        [Synth]::Noise($b, $t + 0.01, 0.09, 2600, 900, 0.35 * $a, 0.1, 2.0)              # 돌가루
    }
}

# 흙 파편이 바닥에 튀는 소리: 작고 둔한 "투둑" (낮게 걸러진 짧은 노이즈를 흩뿌림, 뒤로 갈수록 작게)
function Add-DirtScatter($b, $start, $count, $spread, $amp) {
    for ($k = 0; $k -lt $count; $k++) {
        $r = (($k * 4253) % 89) / 89.0
        $t = $start + $spread * ($k / [double]$count) + 0.025 * $r
        $a = $amp * (1.0 - 0.7 * $k / [double]$count)
        [Synth]::Noise($b, $t, 0.03, 1400 + 600 * $r, 500, $a, 0.05, 2.0)
        [Synth]::Tone($b, $t, 0.03, 180 + 120 * $r, 90, 0.3 * $a, 0.05, 2.5)
    }
}

# 차징 첫 타: 큰 쇳덩이로 바닥을 내려찍는 소리 — 묵직한 쇠 울림(낮은 비배음) + 땅이 꺼지는 쿵 + 짧은 균열 + 튀는 흙
$b = [Synth]::Buf(1.4)
[Synth]::Noise($b, 0, 0.02, 4500, 3000, 0.8, 0.05, 1.0)          # 부딪히는 순간 크랙
[Synth]::Metal($b, 0, 1.0, 92, 0.9, 0.38)                         # 큰 쇳덩이 울림
[Synth]::Metal($b, 0, 0.6, 177, 0.45, 0.22)
[Synth]::Tone($b, 0, 0.8, 58, 20, 2.0, 0.003, 1.3)                # 땅이 꺼지는 쿵
[Synth]::Noise($b, 0, 0.45, 1600, 150, 0.8, 0.02, 1.8)           # 흙이 터지는 몸통
Add-DirtScatter $b 0.12 10 0.6 0.35
Save 'SW_ChargedSlash' $b 0.92 0.35 0.5
# 차징 파도(1~3구간마다): 충격파가 "펑" 터지며 흙 파편이 바닥에 튄다
$b = [Synth]::Buf(1.1)
[Synth]::Noise($b, 0, 0.02, 3500, 2500, 0.7, 0.05, 1.0)          # 펑의 앞머리
[Synth]::Tone($b, 0, 0.4, 85, 30, 1.6, 0.003, 1.6)                # 펑 (짧고 묵직)
[Synth]::Noise($b, 0, 0.3, 2200, 160, 1.0, 0.01, 2.2)            # 터지는 공기
Add-DirtScatter $b 0.08 12 0.55 0.45                               # 흙 파편 투둑
Save 'SW_ChargedWave' $b 0.88 0.3 0.45
# 대시 베기(질풍): 바람을 가르는 소리 — 좁은 대역의 바람이 빠르게 높아졌다가 빠지는 "쉭" + 가는 휘파람 (쇳소리 없음)
$b = [Synth]::Buf(0.6)
[Synth]::Noise($b, 0, 0.32, 1200, 6500, 1.0, 0.35, 2.2)          # 가르는 바람 (점점 밝게)
[Synth]::Noise($b, 0.04, 0.22, 4000, 1500, 0.5, 0.2, 2.0)        # 지나간 뒤 빠지는 꼬리
[Synth]::Tone($b, 0.02, 0.25, 1500, 2600, 0.12, 0.4, 2.0)         # 가는 휘파람
Save 'SW_DashSlash' $b 0.7 0.2 0.3
# 대시: 망토가 펄럭이며 몸을 던지는 낮은 바람
$b = [Synth]::Buf(0.5); [Synth]::Noise($b, 0, 0.3, 150, 900, 1.0, 0.25, 1.8); Save 'SW_Dash' $b 0.55 0.25 0.4

# ---- 산탄 ----
# 발사: 저음의 묵직한 폭발(깊은 쿵 + 어두운 폭발 노이즈) + 샷건의 날카로운 총성 + 낮은 탄피 소리
$b = [Synth]::Buf(1.4)
[Synth]::Noise($b, 0, 0.025, 6000, 3000, 0.9, 0.05, 1.0)        # 총성(크랙)
[Synth]::Noise($b, 0, 0.7, 2200, 120, 1.0, 0.01, 2.2)           # 폭발 몸통
[Synth]::Tone($b, 0, 0.7, 62, 24, 1.6, 0.004, 1.6)              # 깊은 쿵
[Synth]::Tone($b, 0, 0.25, 140, 55, 0.7, 0.004, 2.5)
# 가스 배출: 총열에서 빠지는 짧은 "치익"
[Synth]::Noise($b, 0.22, 0.16, 5000, 2500, 0.3, 0.15, 1.5)
# 철컥: 두 번 맞물리는 쇳소리 (젖히고 닫힘)
[Synth]::Noise($b, 0.32, 0.015, 4000, 4000, 0.5, 0.05, 1.0); [Synth]::Metal($b, 0.32, 0.12, 820, 0.22, 0.025)
[Synth]::Noise($b, 0.43, 0.02, 3500, 3500, 0.6, 0.05, 1.0);  [Synth]::Metal($b, 0.43, 0.15, 640, 0.28, 0.03)
# 가스에 밀려 튀어나가는 탄피 "퓩" + 바닥에 떨어져 튀는 낮은 금속음
[Synth]::Noise($b, 0.45, 0.06, 3000, 1500, 0.2, 0.1, 2.0)
foreach ($k in @(@(0.72, 1.0), @(0.86, 0.55), @(0.95, 0.3))) {
    [Synth]::Metal($b, $k[0], 0.25, 1150, 0.08 * $k[1], 0.06)
}
Save 'SW_Shotgun' $b 0.92 0.4 0.65
# 피격 폭발: 낮은 톤의 묵직한 파열음
$b = [Synth]::Buf(1.2); [Synth]::Noise($b, 0, 0.02, 3000, 3000, 0.6, 0.05, 1.0); [Synth]::Noise($b, 0, 0.7, 1100, 70, 1.0, 0.01, 1.8); [Synth]::Tone($b, 0, 0.7, 52, 20, 1.6, 0.004, 1.4); Save 'SW_ShotgunBlast' $b 0.9 0.4 0.65

# ---- 피격 ----
# 적 피격: 살을 베는 둔탁한 타격
$b = [Synth]::Buf(0.45); [Synth]::Noise($b, 0, 0.12, 1800, 300, 1.0, 0.02, 2.0); [Synth]::Tone($b, 0, 0.18, 140, 60, 0.9, 0.01, 2.0); Save 'SW_HitEnemy' $b 0.6 0.25 0.35
# 플레이어 피격: 더 무겁고 낮은 충격 + 짧은 갑옷 울림
$b = [Synth]::Buf(0.6); [Synth]::Noise($b, 0, 0.16, 1200, 200, 1.0, 0.02, 2.0); [Synth]::Tone($b, 0, 0.3, 95, 40, 1.2, 0.01, 1.6); [Synth]::Metal($b, 0, 0.3, 140, 0.15, 0.12); Save 'SW_HitPlayer' $b 0.8 0.3 0.4

# ---- 적 ----
# 원거리 발사: 낮게 울리는 어둠의 탄
$b = [Synth]::Buf(0.6); [Synth]::Tone($b, 0, 0.35, 260, 110, 0.8, 0.05, 1.5); [Synth]::Noise($b, 0, 0.3, 900, 250, 0.6, 0.1, 1.8); Save 'SW_EnemyShoot' $b 0.5 0.4 0.5
# 공격 예고: 낮은 으르렁 (작게)
$b = [Synth]::Buf(0.6); [Synth]::Tone($b, 0, 0.4, 70, 120, 0.8, 0.6, 1.0); [Synth]::Noise($b, 0, 0.4, 200, 500, 0.5, 0.6, 1.0); Save 'SW_EnemyWindup' $b 0.35 0.3 0.4
# 사망: 쓰러지며 흩어지는 낮은 소리
$b = [Synth]::Buf(1.1); [Synth]::Tone($b, 0, 0.5, 90, 30, 1.0, 0.01, 1.5); [Synth]::Noise($b, 0, 0.8, 900, 60, 0.9, 0.05, 1.5); Save 'SW_EnemyDeath' $b 0.7 0.45 0.6
# 엘리트 예고: 땅이 울리는 깊은 으르렁
$b = [Synth]::Buf(0.9); [Synth]::Tone($b, 0, 0.6, 45, 85, 1.0, 0.7, 1.0); [Synth]::Noise($b, 0, 0.6, 120, 400, 0.7, 0.7, 1.0); Save 'SW_EliteWindup' $b 0.65 0.35 0.5
# 엘리트 돌진: 낮은 돌풍 + 발구름
$b = [Synth]::Buf(0.9); [Synth]::Noise($b, 0, 0.55, 150, 900, 1.0, 0.1, 1.2); [Synth]::Tone($b, 0, 0.5, 60, 40, 0.8, 0.05, 1.5); Save 'SW_EliteCharge' $b 0.7 0.3 0.45
# 엘리트 내려찍기: 큰 쿵 + 흙과 돌 파편 + 긴 잔향
$b = [Synth]::Buf(1.6); [Synth]::Tone($b, 0, 0.9, 48, 18, 1.8, 0.003, 1.4); [Synth]::Noise($b, 0, 0.7, 2000, 120, 1.0, 0.01, 2.0); [Synth]::Noise($b, 0.08, 0.5, 900, 300, 0.4, 0.2, 1.5); Save 'SW_EliteSlam' $b 0.92 0.45 0.75

# ---- 포격형 엘리트 ----
# 공격 예고: 전기가 차오르는 듯 올라가는 웅웅음
$b = [Synth]::Buf(1.0); [Synth]::Tone($b, 0, 0.85, 110, 420, 0.8, 0.8, 1.0); [Synth]::Tone($b, 0, 0.85, 220, 840, 0.25, 0.8, 1.0); [Synth]::Noise($b, 0, 0.85, 800, 2500, 0.25, 0.8, 1.0); Save 'SW_ArtilleryWindup' $b 0.45 0.2 0.3
# 곡사 포탄 발사: 통에서 튀어나가는 "퐁"
$b = [Synth]::Buf(0.5); [Synth]::Tone($b, 0, 0.2, 190, 85, 1.0, 0.01, 1.8); [Synth]::Noise($b, 0, 0.16, 900, 200, 0.6, 0.02, 2.0); Save 'SW_MortarLaunch' $b 0.6 0.2 0.3
# 곡사 포탄 폭발: 짧은 크랙 + 묵직한 펑 + 흙 파편
$b = [Synth]::Buf(1.0); [Synth]::Noise($b, 0, 0.02, 5000, 3000, 0.7, 0.05, 1.0); [Synth]::Tone($b, 0, 0.45, 75, 26, 1.5, 0.003, 1.5); [Synth]::Noise($b, 0, 0.35, 2600, 150, 1.0, 0.01, 2.0); Add-DirtScatter $b 0.06 8 0.4 0.35; Save 'SW_MortarExplode' $b 0.85 0.3 0.45
# 스프링클러: 탄이 빠르게 연달아 튀어나가는 "툭툭툭" (1.6초)
$b = [Synth]::Buf(1.8); for ($k = 0; $k -lt 16; $k++) { [Synth]::Noise($b, $k * 0.1, 0.03, 3000, 1500, 0.6, 0.05, 2.0); [Synth]::Tone($b, $k * 0.1, 0.05, 700, 320, 0.5, 0.05, 2.0) }; Save 'SW_Sprinkler' $b 0.5 0.2 0.3
# 레이저 발사: 높은 곳에서 떨어지는 "지잉" + 지글거림 + 낮은 웅
$b = [Synth]::Buf(0.8); [Synth]::Tone($b, 0, 0.45, 1700, 280, 0.8, 0.01, 1.2); [Synth]::Noise($b, 0, 0.4, 7000, 1500, 0.5, 0.02, 1.4); [Synth]::Tone($b, 0, 0.5, 90, 70, 0.6, 0.05, 1.5); Save 'SW_LaserFire' $b 0.7 0.2 0.3
# 탄약 획득: 탄을 밀어 넣는 "철컥" 두 번
$b = [Synth]::Buf(0.4); [Synth]::Noise($b, 0, 0.015, 4000, 4000, 0.5, 0.05, 1.0); [Synth]::Metal($b, 0, 0.12, 900, 0.25, 0.025); [Synth]::Noise($b, 0.09, 0.02, 3500, 3500, 0.6, 0.05, 1.0); [Synth]::Metal($b, 0.09, 0.15, 680, 0.3, 0.03); Save 'SW_AmmoPickup' $b 0.5 0.2 0.3

# 불타는 탄약 획득: 불이 확 붙는 "화르륵" (위로 밝아지는 바람 + 낮은 붕) + 탄 넣는 철컥
$b = [Synth]::Buf(0.8); [Synth]::Noise($b, 0, 0.5, 400, 3500, 0.9, 0.25, 1.4); [Synth]::Tone($b, 0, 0.4, 90, 60, 0.6, 0.1, 1.5); [Synth]::Noise($b, 0.05, 0.015, 4000, 4000, 0.4, 0.05, 1.0); [Synth]::Metal($b, 0.05, 0.12, 900, 0.2, 0.025); Save 'SW_BurningAmmoPickup' $b 0.6 0.2 0.3
# 불타는 탄약 지속 루프(4초): 장작 타는 소리 — 낮게 깔리는 화염(낮게 거른 노이즈, 일정) + 쉬익 하는 바람 + 불규칙한 "틱틱"(수분이 터지는 소리)과 가끔 "탁" 하는 장작 튐.
# 루프라 잔향을 넣지 않고, 소리는 모두 루프 안에서 끝나게 둔다. 바닥 노이즈는 낮게 걸러져서 루프 이음매가 거의 들리지 않는다.
$len = 4.0
$b = [Synth]::Buf($len)
[Synth]::Noise($b, 0, $len, 260, 260, 0.75, 0.0001, 0.0)              # 낮은 화염
[Synth]::Noise($b, 0, $len, 1400, 1400, 0.12, 0.0001, 0.0)            # 쉬익
for ($k = 0; $k -lt 46; $k++) {
    $r = (($k * 7919) % 101) / 101.0; $r2 = (($k * 3571) % 97) / 97.0
    $t = 0.05 + ($len - 0.15) * (($k * 0.618034) % 1.0)
    [Synth]::Noise($b, $t, 0.006 + 0.008 * $r, 6000, 3500, 0.25 + 0.45 * $r2, 0.05, 2.0)    # 틱
}
foreach ($t in 0.7, 1.9, 2.6, 3.4) { [Synth]::Noise($b, $t, 0.03, 2500, 900, 0.7, 0.03, 2.0); [Synth]::Tone($b, $t, 0.04, 700, 300, 0.3, 0.05, 2.0) }  # 탁
[Synth]::Write((Join-Path $OutDir 'SW_ShotgunBurnLoop.wav'), $b, 0.5)

# ---- 기타 ----
# 회복약: 전형적인 체력 회복음 — 위로 올라가는 반짝이는 장조 아르페지오(C6-E6-G6-C7) + 부드럽게 차오르는 상승음 + 반짝이 가루
$b = [Synth]::Buf(1.3)
[Synth]::Tone($b, 0, 0.45, 520, 1560, 0.35, 0.5, 1.2)                     # 차오르는 "휘잉"
[Synth]::Noise($b, 0, 0.5, 6000, 9000, 0.12, 0.6, 1.0)                    # 반짝이 바람
$k = 0; foreach ($f in 1046.5, 1318.5, 1568.0, 2093.0) { [Synth]::Bell($b, 0.05 + 0.07 * $k, $f, 0.5, 0.32); $k++ }
[Synth]::Bell($b, 0.36, 2637.0, 0.3, 0.5)                                 # 마지막 반짝 (E7)
foreach ($j in 0..5) { [Synth]::Tone($b, 0.4 + 0.07 * $j, 0.06, 3500 + 400 * ($j % 3), 4200 + 400 * ($j % 3), 0.07, 0.1, 2.0) }  # 반짝이 가루
Save 'SW_Pickup' $b 0.5 0.4 0.4
# UI 클릭: 둔한 나무/돌 두드림
$b = [Synth]::Buf(0.25); [Synth]::Noise($b, 0, 0.04, 900, 400, 1.0, 0.05, 2.0); [Synth]::Tone($b, 0, 0.06, 300, 180, 0.6, 0.02, 2.0); Save 'SW_UIClick' $b 0.4 0.2 0.3

# ---- BGM: 20초 루프, 오래된 나무가 있는 한가로운 숲 (참고: 라테일 '고목나무 숲' BGM의 분위기) ----
# 참고곡의 멜로디를 옮기지 않고 분위기만 따른 새 곡이다. 참고곡 설명: 기존 숲 음악보다 휴식 같은 느낌으로 차분하고 귀엽게.
#  - F장조, 96BPM, 8마디(F - C/E - Dm - Bb - F - C - Bb - C7)
#  - 오르골(Bell)이 귀여운 주선율, 플루트(Soft)가 앞 4마디는 긴 음으로 받치고 뒤 4마디는 한 옥타브 아래로 따라 부른다
#  - 통기타풍 8분음 아르페지오(Pluck), 둥근 베이스, 아주 옅은 현악 패드
#  - 가벼운 킥·셰이커·림 클릭, 가끔 새소리
# 이음매: 모든 음은 루프 안에서 시작하고, 여운과 잔향은 Fold로 루프 앞에 접어 넣는다.
$beat = 60.0 / 96.0
$len = 32 * $beat
function M($m) { 440.0 * [math]::Pow(2.0, ($m - 69) / 12.0) }
$b = [Synth]::Buf($len + 5.0)

# 화음 (베이스, 화음 음 4개) — MIDI 번호
$chords = @(
    @{ Bass = 41; Notes = @(53, 57, 60, 65) },   # F
    @{ Bass = 40; Notes = @(48, 52, 55, 60) },   # C/E
    @{ Bass = 38; Notes = @(50, 53, 57, 62) },   # Dm
    @{ Bass = 34; Notes = @(46, 50, 53, 58) },   # Bb
    @{ Bass = 41; Notes = @(53, 57, 60, 65) },   # F
    @{ Bass = 36; Notes = @(48, 52, 55, 60) },   # C
    @{ Bass = 34; Notes = @(46, 50, 53, 58) },   # Bb
    @{ Bass = 36; Notes = @(48, 52, 55, 58) }    # C7
)
$arp = @(0, 2, 1, 3, 2, 1, 3, 2)
for ($c = 0; $c -lt 8; $c++) {
    $t0 = $c * 4 * $beat; $ch = $chords[$c]
    # 베이스: 1박과 3박 반
    [Synth]::Pluck($b, $t0, (M $ch.Bass), 0.42, 1.1)
    [Synth]::Pluck($b, $t0 + 2.5 * $beat, (M ($ch.Bass + 12)), 0.22, 0.7)
    # 통기타풍 8분음 아르페지오
    for ($e = 0; $e -lt 8; $e++) {
        $humanize = 0.008 * ((($c * 5 + $e * 3) % 5) - 2)
        $amp = if ($e % 2 -eq 0) { 0.14 } else { 0.10 }
        [Synth]::Pluck($b, $t0 + $e * 0.5 * $beat + $humanize, (M ($ch.Notes[$arp[$e]] + 12)), $amp, 0.45)
    }
    # 옅은 현악 패드
    foreach ($n in $ch.Notes[1..3]) { [Synth]::Soft($b, $t0, 4 * $beat - 0.1, (M $n), 0.035, 0.5, 0.6, 0.003, 0.0) }
    # 가벼운 타악: 킥(1·3박), 림 클릭(2·4박), 셰이커(엇박)
    foreach ($q in 0, 2) { [Synth]::Tone($b, $t0 + $q * $beat, 0.14, 120, 48, 0.32, 0.02, 2.0) }
    foreach ($q in 1, 3) { [Synth]::Noise($b, $t0 + $q * $beat, 0.03, 3200, 2200, 0.12, 0.05, 2.0) }
    for ($q = 0; $q -lt 4; $q++) { [Synth]::Noise($b, $t0 + ($q + 0.5) * $beat, 0.05, 8000, 9000, 0.05, 0.2, 2.0) }
}

# 주선율 (박, MIDI, 길이(박)) — 오르골
$melody = @(
    @(0, 81, 1), @(1, 79, 0.5), @(1.5, 77, 0.5), @(2, 72, 1), @(3, 77, 1),
    @(4, 76, 1.5), @(5.5, 74, 0.5), @(6, 72, 1), @(7, 67, 1),
    @(8, 77, 0.5), @(8.5, 76, 0.5), @(9, 74, 1), @(10, 69, 1), @(11, 74, 1),
    @(12, 72, 1.5), @(13.5, 70, 0.5), @(14, 69, 1), @(15, 67, 1),
    @(16, 69, 0.5), @(16.5, 72, 0.5), @(17, 77, 1), @(18, 81, 1), @(19, 79, 0.5), @(19.5, 77, 0.5),
    @(20, 79, 1.5), @(21.5, 76, 0.5), @(22, 72, 2),
    @(24, 74, 1), @(25, 77, 1), @(26, 82, 1), @(27, 81, 0.5), @(27.5, 79, 0.5),
    @(28, 79, 1), @(29, 76, 1), @(30, 72, 1), @(31, 76, 0.5), @(31.5, 79, 0.5)
)
foreach ($n in $melody) {
    $t = $n[0] * $beat
    [Synth]::Bell($b, $t, (M $n[1]), 0.3, 0.5)
    [Synth]::Bell($b, $t, (M ($n[1] + 12)), 0.06, 0.3)          # 한 옥타브 위 반짝임
    if ($n[0] -ge 16) {                                           # 뒤 4마디: 플루트가 한 옥타브 아래로 따라 부름
        [Synth]::Soft($b, $t, $n[2] * $beat * 0.92, (M ($n[1] - 12)), 0.11, 0.05, 0.18, 0.006, 0.04)
    }
}
# 앞 4마디: 플루트 긴 음 (A4 - G4 - F4 - F4)
$k = 0; foreach ($m in 69, 67, 65, 65) { [Synth]::Soft($b, $k * 4 * $beat + 0.05, 3.6 * $beat, (M $m), 0.09, 0.25, 0.4, 0.006, 0.04); $k++ }

# 새소리: 짧게 두세 번 지저귐
foreach ($at in 6.2, 15.4) { foreach ($j in 0..2) { [Synth]::Tone($b, $at + 0.11 * $j, 0.07, 2900 + 300 * $j, 4300, 0.05, 0.15, 1.6) } }

$b = [Synth]::Reverb($b, 0.22, 0.4)
$b = [Synth]::Fold($b, $len)
[Synth]::Write((Join-Path $OutDir 'SW_BGM_Loop.wav'), $b, 0.5)

Get-ChildItem $OutDir -Filter *.wav | ForEach-Object { "{0,-20} {1,8:N1} KB" -f $_.BaseName, ($_.Length / 1KB) }
