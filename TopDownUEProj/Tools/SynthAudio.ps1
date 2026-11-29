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

    // 활로 켜는 현(첼로·바이올린·비올라·콘트라베이스): 톱니파에 가까운 배음(1/k, 위로 갈수록 bright^k로 줄임) +
    // 늦게 걸리는 비브라토 + 아주 약한 활 마찰 노이즈 + 느린 어택·릴리스. bright가 낮을수록 어둡고 따뜻하다.
    public static void Bowed(float[] b, double start, double dur, double f, double amp, double attack, double release, double vib, double bright)
    {
        int s0 = (int)(start * Rate), n = (int)((dur + release) * Rate);
        double phase = 0, y = 0;
        for (int i = Math.Max(0, -s0); i < n && s0 + i < b.Length; i++)
        {
            double t = (double)i / Rate;
            double env = t < attack ? Math.Sin(0.5 * Math.PI * t / attack) : (t < dur ? 1.0 : Math.Max(0, 1 - (t - dur) / release));
            env *= env;
            double v = 1 + vib * Math.Min(1.0, Math.Max(0, (t - 0.25) / 0.5)) * Math.Sin(2 * Math.PI * 5.3 * t);
            phase += 2 * Math.PI * f * v / Rate;
            double s = 0, g = 1;
            for (int k = 1; k <= 10; k++) { s += g * Math.Sin(k * phase) / k; g *= bright; }
            y += 0.08 * ((Rng.NextDouble() * 2 - 1) - y);
            b[s0 + i] += (float)((s + 0.05 * y) * amp * env);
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

# 대시 베기 틱: 짧고 날카로운 "딕" (0.1초마다 5번 이어져 "티디디딕")
$b = [Synth]::Buf(0.12); [Synth]::Noise($b, 0, 0.012, 9000, 6000, 0.6, 0.05, 1.5); [Synth]::Metal($b, 0, 0.06, 1900, 0.35, 0.018); [Synth]::Tone($b, 0, 0.035, 2600, 1500, 0.35, 0.05, 2.0); Save 'SW_DashSlashTick' $b 0.55 0.1 0.2

# ---- 필살기 ----
# 게이지 가득: 심장 박동 "두-근" + 위에 얹힌 맑은 반짝임
$b = [Synth]::Buf(1.0)
[Synth]::Tone($b, 0, 0.16, 70, 42, 1.0, 0.05, 2.0); [Synth]::Noise($b, 0, 0.05, 300, 120, 0.4, 0.05, 2.0)
[Synth]::Tone($b, 0.22, 0.14, 62, 40, 0.7, 0.05, 2.0); [Synth]::Noise($b, 0.22, 0.05, 280, 120, 0.3, 0.05, 2.0)
$k = 0; foreach ($f in 1568.0, 2093.0, 2637.0) { [Synth]::Bell($b, 0.05 + 0.08 * $k, $f, 0.12, 0.35); $k++ }
Save 'SW_UltReady' $b 0.6 0.3 0.4
# 사운드 흐름: (1) 화면이 어두워지며 낮은 "슈우웅" → (2) 기를 모을수록 게임 소리가 줄어 진공(무음, 코드에서 SoundMix로)
#            → (3) 공격 직전 "피칭" → (4) 찌르기 "파열음"과 함께 소리가 돌아옴 → (5) 풍압·충격파 "콰과광"
# (3)~(5)는 SC_Ultimate 사운드 클래스라 진공 중에도 줄지 않는다.
# (1) 기 모으기(2초, 진공 중에도 들리는 SC_Ultimate): 태풍의 눈으로 들어가듯 — 낮은 "슈우웅"으로 시작해
#     바람 소용돌이가 점점 빨라지고 커지다가(바람 알갱이의 밝기가 회전하듯 오르내림, 회전이 2→10Hz로 빨라짐)
#     1.7초에 뚝 끊기고, 그 뒤 0.3초는 아주 작은 낮은 웅웅만 남는 고요(눈).
$b = [Synth]::Buf(2.2)
$eye = 1.7
[Synth]::Noise($b, 0, $eye, 110, 420, 0.8, 0.3, 0.3)                       # 낮은 슈우웅 (눈에서 끊기도록 짧게 맺음)
$phase = 0.0; $t = 0.0
while ($t -lt $eye - 0.1) {
    $p = $t / $eye
    $rate = 2.0 + 8.0 * $p * $p                                              # 소용돌이가 빨라짐
    $phase += 2 * [math]::PI * $rate * 0.035
    $swirl = 0.5 + 0.5 * [math]::Sin($phase)
    $cut = 300 + (900 + 2600 * $p) * $swirl
    $amp = (0.15 + 0.85 * $p) * (0.55 + 0.45 * $swirl)
    [Synth]::Noise($b, $t, 0.12, $cut, $cut * 0.8, 0.55 * $amp, 0.3, 1.2)
    $t += 0.035
}
[Synth]::Tone($b, 0, $eye, 55, 120, 0.5, 0.6, 0.15)                         # 차오르는 낮은 음
[Synth]::Tone($b, $eye, 0.5, 46, 44, 0.08, 0.3, 1.0)                        # 눈 안의 고요: 아주 작은 웅
Save 'SW_UltCharge' $b 0.75 0.15 0.3
# (3) "피칭": 칼이 번뜩이는 소리 — 짧게 치켜 올라가는 "피"(빠른 상승 휘파람 + 공기 긁힘) 바로 뒤
#     날카롭게 쓸고 지나가는 "칭"(밝은 금속 쓸림 노이즈 + 살짝 어긋난 두 금속 울림)
$b = [Synth]::Buf(0.9)
[Synth]::Tone($b, 0, 0.05, 1800, 5200, 0.45, 0.2, 1.2)                      # 피
[Synth]::Noise($b, 0, 0.05, 4000, 8000, 0.3, 0.3, 1.2)
[Synth]::Noise($b, 0.045, 0.3, 9000, 5000, 0.8, 0.02, 2.2)                  # 칭: 금속 쓸림
[Synth]::Metal($b, 0.045, 0.6, 1480, 0.45, 0.2)
[Synth]::Metal($b, 0.047, 0.6, 1517, 0.35, 0.18)                            # 살짝 어긋나 반짝이는 울림
[Synth]::Tone($b, 0.045, 0.4, 6400, 6000, 0.12, 0.02, 2.0)
Save 'SW_UltPing' $b 0.75 0.3 0.4
# (4) 찌르기 "파열음": 공기가 찢어지는 큰 크랙 + 넓은 대역의 터지는 압력 + 깊은 쾅 + 짧은 꼬리
$b = [Synth]::Buf(1.2)
[Synth]::Noise($b, 0, 0.015, 12000, 9000, 1.0, 0.02, 1.0)        # 찢어지는 크랙
[Synth]::Noise($b, 0, 0.12, 9000, 1500, 1.0, 0.01, 1.6)          # 파열
[Synth]::Tone($b, 0, 0.1, 2600, 400, 0.6, 0.01, 1.5)
[Synth]::Tone($b, 0.005, 0.7, 90, 26, 2.2, 0.003, 1.3)           # 깊은 쾅
[Synth]::Noise($b, 0.03, 0.8, 600, 90, 0.6, 0.05, 1.4)           # 꼬리
Save 'SW_UltThrust' $b 0.95 0.3 0.45
# (5) 풍압·충격파 "콰과광" — 작은 스피커에서도 들리도록 중·고역을 충분히 넣는다(이전 버전은 대부분 25~85Hz 저음이라 거의 안 들렸다).
#     콰-과-광 세 번의 폭발: 날카로운 크랙(고역) + 터지는 몸통(1~4kHz에서 시작해 어두워짐) + 묵직한 쾅(150→40Hz, 배음 포함)
#     그 뒤 고리 압력파 "펑펑펑"(중역), 휩쓸리는 거센 바람(800~4kHz), 흩날리는 돌·흙 파편, 길게 울리는 땅
$b = [Synth]::Buf(2.6)
$k = 0; foreach ($t in 0.0, 0.12, 0.27) {
    $a = 1.0 - 0.12 * $k
    [Synth]::Noise($b, $t, 0.025, 10000, 6000, 0.9 * $a, 0.02, 1.0)       # 크랙
    [Synth]::Noise($b, $t, 0.45, 4000, 300, 1.0 * $a, 0.01, 1.5)          # 터지는 몸통
    [Synth]::Tone($b, $t, 0.6, 150 - 15 * $k, 40, 1.4 * $a, 0.003, 1.4)   # 쾅
    [Synth]::Tone($b, $t, 0.35, 300 - 30 * $k, 90, 0.5 * $a, 0.003, 1.6)  # 쾅의 배음 (작은 스피커용)
    $k++
}
for ($r = 0; $r -lt 6; $r++) {                                            # 압력파 고리
    $t = 0.4 + $r * 0.09
    [Synth]::Noise($b, $t, 0.14, 2200, 600, 0.45 * (1 - $r / 8.0), 0.02, 1.8)
    [Synth]::Tone($b, $t, 0.18, 220 - 15 * $r, 70, 0.35 * (1 - $r / 8.0), 0.01, 1.8)
}
[Synth]::Noise($b, 0.05, 1.8, 800, 4000, 0.7, 0.25, 1.2)                  # 휩쓸리는 거센 바람
[Synth]::Noise($b, 0.2, 1.6, 2500, 900, 0.35, 0.3, 1.3)
Add-StoneBreak $b 0.15 10 0.8 0.6                                         # 흩날리는 돌
Add-DirtScatter $b 0.3 20 1.2 0.4                                         # 흙 파편
[Synth]::Noise($b, 0.3, 2.1, 250, 60, 0.5, 0.1, 1.1)                      # 길게 울리는 땅
Save 'SW_UltWind' $b 0.97 0.35 0.5
# (6) 여파 — 진심 펀치 뒤처럼 하늘이 갈라지는 파열음 + 땅을 흔드는 진동 + 엄청나게 강하고 묵직하고 낮은 바람 충격파 (3.8초, SC_Ultimate)
#     낮은 톤이 중심이지만 작은 스피커에서도 들리도록 100~600Hz 포효와 고역 파열을 같이 넣는다.
$b = [Synth]::Buf(4.2)
[Synth]::Noise($b, 0, 0.05, 14000, 9000, 1.0, 0.01, 1.0)                 # 하늘이 갈라지는 파열
[Synth]::Noise($b, 0, 0.9, 6000, 250, 1.0, 0.005, 1.4)                   # 터지는 몸통
[Synth]::Tone($b, 0, 2.5, 70, 22, 2.2, 0.004, 1.1)                       # 땅이 꺼지는 쿵
[Synth]::Tone($b, 0, 1.2, 160, 50, 0.9, 0.004, 1.3)                      # 쿵의 배음
# 진동: 낮은 바닥 떨림이 빠르게 덜덜거리며 길게 (짧은 낮은 알갱이를 촘촘히)
for ($k = 0; $k -lt 60; $k++) { $t = 0.05 + $k * 0.045; $a = 0.5 * [math]::Exp(-$t / 1.4); [Synth]::Tone($b, $t, 0.05, 90 + 25 * ($k % 3), 60, $a, 0.1, 2.0); [Synth]::Noise($b, $t, 0.04, 700, 300, 0.4 * $a, 0.1, 2.0) }
# 묵직하고 낮은 바람 충격파: "후우우우웅" — 낮은 대역 바람이 크게 부풀며 천천히 일렁인다 (200~700Hz 포효 + 80~250Hz 몸통)
$t = 0.05; while ($t -lt 3.3) { $sw = 0.5 + 0.5 * [math]::Sin($t * 7.0); $env = [math]::Min(1.0, $t / 0.25) * [math]::Exp(-($t - 0.25) / 1.6); [Synth]::Noise($b, $t, 0.16, 250 + 450 * $sw, 200 + 300 * $sw, 0.9 * $env, 0.3, 1.2); [Synth]::Noise($b, $t, 0.16, 140, 90, 0.9 * $env, 0.3, 1.2); $t += 0.06 }
[Synth]::Noise($b, 0.1, 3.0, 1200, 3500, 0.35, 0.15, 1.3)                # 휩쓸리는 고역 바람
Add-StoneBreak $b 0.15 14 1.2 0.7                                        # 부서져 날아가는 돌
Add-DirtScatter $b 0.4 28 2.2 0.45                                       # 쏟아지는 흙·파편
Save 'SW_UltAftermath' $b 1.0 0.35 0.5

# ---- 샷건 탄피가 바닥에 떨어지는 "탁" (0.2초) ----
# 플라스틱 몸통 + 황동 머리: 속 빈 플라스틱의 짧고 둔한 "톡" + 황동 테의 작고 높은 "팅" + 닿는 순간의 마찰.
# 튈 때마다 코드에서 볼륨을 줄이고 피치를 올려 "탁, 타닥"이 되게 한다.
$b = [Synth]::Buf(0.25)
[Synth]::Noise($b, 0, 0.012, 7000, 3500, 0.45, 0.02, 1.5)                # 닿는 순간
[Synth]::Tone($b, 0, 0.035, 1250, 750, 0.45, 0.01, 1.8)                  # 속 빈 플라스틱 "톡"
[Synth]::Tone($b, 0, 0.05, 520, 380, 0.25, 0.01, 1.8)                    # 몸통 (작은 스피커에서도 들리게)
[Synth]::Metal($b, 0.002, 0.18, 3600, 0.22, 0.03)                        # 황동 머리 "팅"
Save 'SW_ShellDrop' $b 0.7 0.15 0.3

# ---- 콤보 3타 칼날 용오름 (1.4초) ----
# 이전 판은 높고(2.4kHz) 짧은 쇳소리가 촘촘해서 동전 떨어지는 소리처럼 들렸다는 피드백. 전면 교체:
#  (1) "쿠와왕": 땅을 치고 솟는 낮은 쿵 + 터지는 몸통 + 일렁이는 포효(와-왕)
#  (2) 솟구치는 바람: 차단 주파수가 위로 쓸려 올라가는 거센 바람 + 낮게 휘도는 회오리 소리
#  (3) 칼날끼리 부딪힘: 낮고 무거운 "깡" 금속음(900~1300Hz, 길게 울림) + 칼날이 긁히는 마찰 + 몸통. 5틱에 맞춰 0.1초 간격 5번
$b = [Synth]::Buf(1.6)
# (1) 쿠와왕
[Synth]::Tone($b, 0.0, 0.55, 95, 38, 1.1, 0.003, 1.3)                    # 쿵
[Synth]::Tone($b, 0.0, 0.35, 190, 70, 0.5, 0.003, 1.5)                   # 쿵의 배음 (작은 스피커용)
[Synth]::Noise($b, 0.0, 0.5, 3000, 350, 0.9, 0.01, 1.4)                  # 터지는 몸통 "쿠"
for ($g = 0; $g -lt 14; $g++) {                                           # 일렁이는 포효 "와-왕": 낮은 바람 덩어리가 출렁이며 커졌다 잦아든다
    $t = 0.06 + $g * 0.045
    $a = 0.7 * [Math]::Sin([Math]::PI * ($g + 1) / 15.0) * (0.7 + 0.3 * [Math]::Sin($g * 2.3))
    [Synth]::Noise($b, $t, 0.16, 1100, 450, $a, 0.3, 1.4)
    [Synth]::Tone($b, $t, 0.14, 150 + 6 * $g, 110, 0.18 * $a, 0.2, 1.6)
}
# (2) 솟구치는 바람
[Synth]::Noise($b, 0.02, 1.2, 350, 4200, 0.75, 0.2, 1.25)                 # 아래에서 위로 쓸려 올라가는 거센 바람
[Synth]::Noise($b, 0.1, 1.1, 1800, 6500, 0.3, 0.3, 1.3)                   # 높은 바람결
for ($g = 0; $g -lt 18; $g++) {                                           # 회오리: 도는 속도(초당 6바퀴)로 일렁이는 중역 바람
    $t = 0.05 + $g * 0.055
    $a = 0.32 * [Math]::Sin([Math]::PI * ($g + 1) / 19.0)
    [Synth]::Noise($b, $t, 0.1, 700 + 90 * $g, 1200 + 140 * $g, $a, 0.45, 1.3)
}
# (3) 칼날끼리 부딪힘 x5 (틱 리듬)
for ($k = 0; $k -lt 5; $k++) {
    $t = 0.04 + $k * 0.1
    $a = 1.0 - $k * 0.1
    [Synth]::Noise($b, $t, 0.008, 9000, 7000, 0.5 * $a, 0.02, 1.5)                 # 맞닿는 순간
    [Synth]::Metal($b, $t, 0.5, 980 + 110 * (($k * 3) % 4), 0.32 * $a, 0.14)       # 무거운 "깡" (길게 울림)
    [Synth]::Metal($b, $t + 0.004, 0.35, 1520 + 90 * (($k * 2) % 3), 0.16 * $a, 0.09) # 맞은편 칼날
    [Synth]::Noise($b, $t + 0.01, 0.09, 6000, 2500, 0.22 * $a, 0.1, 1.6)          # 칼날이 긁히며 미끄러짐 "스앙"
    [Synth]::Tone($b, $t, 0.06, 420, 200, 0.25 * $a, 0.01, 1.8)                    # 부딪힐 때 손에 오는 몸통
}
Add-StoneBreak $b 0.05 6 0.5 0.35                                         # 뜯겨 나가는 바닥
Add-DirtScatter $b 0.1 16 0.9 0.3                                         # 빨려 오르는 흙
Save 'SW_BladeTornado' $b 0.95 0.3 0.45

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

# ---- BGM: 약 53초 루프, 현악 중심의 서정적인 곡 (참고: 클레르 옵스퀴르: 33 원정대 'Lumière'의 분위기) ----
# 참고곡의 멜로디·화성 진행을 옮기지 않고, 분위기(첼로·바이올린이 이끄는 우수 어린 신낭만주의 현악, 프랑스풍 서정)만 따른 새 곡이다.
#  - D단조, 72BPM, 4/4, 16마디 = A(8마디: 첼로가 노래, 바이올린은 뒤에서 길게) + B(8마디: 바이올린이 높게 노래, 첼로가 대선율)
#  - A: Dm - Bb - F - C - Dm - Gm - A - Dm / B: Bb - F - Gm - Dm - Bb - C - A - A7(다시 A로)
#  - 활 현(Bowed): 첼로 선율, 바이올린 선율, 비올라 화음 패드, 콘트라베이스 근음. 하프풍 8분음 아르페지오(Pluck)를 옅게
#  - 연주회장 잔향(진하게). 이음매는 Fold로 루프 앞에 접어 넣는다.
$beat = 60.0 / 72.0
$len = 64 * $beat
function M($m) { 440.0 * [math]::Pow(2.0, ($m - 69) / 12.0) }
$b = [Synth]::Buf($len + 6.0)

$chords = @(
    @{ Bass = 38; Notes = @(50, 53, 57) },   # Dm
    @{ Bass = 34; Notes = @(50, 53, 58) },   # Bb
    @{ Bass = 41; Notes = @(53, 57, 60) },   # F
    @{ Bass = 36; Notes = @(52, 55, 60) },   # C
    @{ Bass = 38; Notes = @(50, 53, 57) },   # Dm
    @{ Bass = 43; Notes = @(50, 55, 58) },   # Gm
    @{ Bass = 45; Notes = @(49, 52, 57) },   # A
    @{ Bass = 38; Notes = @(50, 53, 57) },   # Dm
    @{ Bass = 34; Notes = @(50, 53, 58) },   # Bb
    @{ Bass = 41; Notes = @(53, 57, 60) },   # F
    @{ Bass = 43; Notes = @(50, 55, 58) },   # Gm
    @{ Bass = 38; Notes = @(50, 53, 57) },   # Dm
    @{ Bass = 34; Notes = @(50, 53, 58) },   # Bb
    @{ Bass = 36; Notes = @(52, 55, 60) },   # C
    @{ Bass = 45; Notes = @(49, 52, 57) },   # A
    @{ Bass = 45; Notes = @(49, 52, 55) }    # A7
)
$arp = @(0, 1, 2, 1, 2, 1, 0, 1)
for ($c = 0; $c -lt 16; $c++) {
    $t0 = $c * 4 * $beat; $ch = $chords[$c]
    # 콘트라베이스: 마디 내내 근음
    [Synth]::Bowed($b, $t0, 4 * $beat - 0.05, (M $ch.Bass), 0.16, 0.35, 0.6, 0.003, 0.55)
    # 비올라 화음 패드: 아주 옅게, 천천히 부풀었다 가라앉음
    foreach ($n in $ch.Notes) { [Synth]::Bowed($b, $t0 + 0.05, 4 * $beat - 0.2, (M $n), 0.045, 0.9, 1.0, 0.004, 0.6) }
    # 통기타 핑거피킹: 엄지로 1·3박 근음, 나머지 손가락으로 8분음 화음 (현악 뒤에서 은은하게)
    foreach ($q in 0, 2) { [Synth]::Pluck($b, $t0 + $q * $beat, (M ($ch.Bass + 12)), 0.11, 1.0) }
    for ($e = 0; $e -lt 8; $e++) {
        if ($e -eq 0 -or $e -eq 4) { continue }
        $humanize = 0.01 * ((($c * 3 + $e * 7) % 5) - 2)
        [Synth]::Pluck($b, $t0 + $e * 0.5 * $beat + $humanize, (M ($ch.Notes[$arp[$e]] + 12)), 0.075, 0.8)
    }
}

# 통기타 선율: 첼로·바이올린이 긴 음을 끄는 자리마다 짧게 대답한다 (선율끼리 겹치지 않게)
$guitar = @(
    @(12.5, 67), @(13, 72), @(13.5, 71), @(14, 67), @(14.5, 64), @(15, 62),            # 4마디 C
    @(28.5, 69), @(29, 74), @(29.5, 72), @(30, 69), @(30.5, 65), @(31, 62), @(31.5, 64), # 8마디 Dm
    @(44.5, 62), @(45, 65), @(45.5, 69), @(46, 67), @(46.5, 65), @(47, 62),             # 12마디 Dm
    @(54.5, 67), @(55, 72), @(55.5, 71),                                                 # 14마디 C
    @(60.5, 61), @(61, 64), @(61.5, 67)                                                  # 16마디 A7
)
foreach ($n in $guitar) { [Synth]::Pluck($b, $n[0] * $beat, (M $n[1]), 0.15, 0.7) }

# A: 첼로 선율 (박, MIDI, 길이)
$cello = @(
    @(0, 57, 1.5), @(1.5, 58, 0.5), @(2, 57, 1), @(3, 53, 1),
    @(4, 50, 2), @(6, 53, 1), @(7, 55, 1),
    @(8, 57, 1.5), @(9.5, 60, 0.5), @(10, 58, 1), @(11, 57, 1),
    @(12, 55, 3), @(15, 52, 1),
    @(16, 53, 1.5), @(17.5, 55, 0.5), @(18, 57, 1), @(19, 62, 1),
    @(20, 62, 1.5), @(21.5, 60, 0.5), @(22, 58, 1), @(23, 55, 1),
    @(24, 57, 2), @(26, 61, 1), @(27, 64, 1),
    @(28, 62, 4),
    # B: 첼로 대선율 (길게)
    @(32, 58, 4), @(36, 57, 4), @(40, 55, 4), @(44, 53, 4),
    @(48, 50, 4), @(52, 52, 4), @(56, 49, 4), @(60, 52, 4)
)
foreach ($n in $cello) { [Synth]::Bowed($b, $n[0] * $beat, $n[1 + 1] * $beat * 0.97, (M $n[1]), 0.30, 0.18, 0.45, 0.007, 0.72) }

# B: 바이올린 선율 / A 후반: 바이올린이 뒤에서 길게
$violin = @(
    @(16, 69, 4), @(20, 70, 4), @(24, 73, 4), @(28, 74, 4),
    @(32, 74, 1.5), @(33.5, 72, 0.5), @(34, 70, 1), @(35, 69, 1),
    @(36, 72, 2), @(38, 69, 1), @(39, 65, 1),
    @(40, 67, 1.5), @(41.5, 69, 0.5), @(42, 70, 1), @(43, 74, 1),
    @(44, 69, 3), @(47, 65, 1),
    @(48, 74, 1), @(49, 77, 1), @(50, 76, 1), @(51, 74, 1),
    @(52, 72, 1.5), @(53.5, 74, 0.5), @(54, 76, 2),
    @(56, 73, 1.5), @(57.5, 74, 0.5), @(58, 76, 1), @(59, 73, 1),
    @(60, 69, 2), @(62, 67, 1), @(63, 64, 1)
)
foreach ($n in $violin) {
    $amp = if ($n[0] -lt 32) { 0.09 } else { 0.22 }        # A에서는 뒤에서 옅게, B에서는 주선율
    [Synth]::Bowed($b, $n[0] * $beat, $n[2] * $beat * 0.97, (M $n[1]), $amp, 0.15, 0.4, 0.009, 0.82)
}

$b = [Synth]::Reverb($b, 0.38, 0.75)
$b = [Synth]::Fold($b, $len)
[Synth]::Write((Join-Path $OutDir 'SW_BGM_Loop.wav'), $b, 0.5)

Get-ChildItem $OutDir -Filter *.wav | ForEach-Object { "{0,-20} {1,8:N1} KB" -f $_.BaseName, ($_.Length / 1KB) }
