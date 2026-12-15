# 程序化生成美术与音频资源（无外部依赖、无版权问题、可复现）
#
# 用途：
#   powershell -File tools/gen_assets.ps1
# 产出（写入 <repo>/Resources）：
#   textures/pieces.png  4 帧 128x128 棋子图集（红圆 / 蓝圆角方 / 绿菱形 / 黄六边形）
#   audio/clear.wav      消除音效
#   audio/combo.wav      连击音效
#   audio/invalid.wav    无效交换音效
#   audio/win.wav        通关音效
#   audio/bgm.wav        8s 可循环 BGM
#
# 脚本用 C#（.NET Framework 自带编译器，Add-Type）生成 PNG 与 16bit PCM WAV。

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
$texDir = Join-Path $repoRoot 'Resources\textures'
$audDir = Join-Path $repoRoot 'Resources\audio'

$cs = @'
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;

public static class GenAssets
{
    // ---------------- textures: pieces.png ----------------
    public static void GenTextures(string outDir)
    {
        Directory.CreateDirectory(outDir);
        const int frame = 128;
        const int count = 4;

        using (var bmp = new Bitmap(frame * count, frame, PixelFormat.Format32bppArgb))
        using (var g = Graphics.FromImage(bmp))
        {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.Clear(Color.Transparent);

            Color[] baseCols = {
                Color.FromArgb(255, 230, 84, 84),   // 1 red
                Color.FromArgb(255, 84, 150, 235),  // 2 blue
                Color.FromArgb(255, 96, 204, 120),  // 3 green
                Color.FromArgb(255, 245, 205, 90),  // 4 yellow
            };

            for (int i = 0; i < count; ++i)
            {
                float x = i * frame + 10f, y = 10f, w = frame - 20f, h = frame - 20f;
                Color c = baseCols[i];
                Color dark = Color.FromArgb(255, (int)(c.R * 0.55), (int)(c.G * 0.55), (int)(c.B * 0.55));
                Color light = Color.FromArgb(255,
                    Math.Min(255, c.R + 45), Math.Min(255, c.G + 45), Math.Min(255, c.B + 45));

                using (var path = new GraphicsPath())
                {
                    switch (i)
                    {
                        case 0: // circle
                            path.AddEllipse(x, y, w, h);
                            break;
                        case 1: // rounded square
                            AddRoundRect(path, x, y, w, h, 26f);
                            break;
                        case 2: // diamond
                            path.AddPolygon(new[] {
                                new PointF(x + w / 2, y), new PointF(x + w, y + h / 2),
                                new PointF(x + w / 2, y + h), new PointF(x, y + h / 2) });
                            break;
                        default: // hexagon
                        {
                            var pts = new PointF[6];
                            for (int k = 0; k < 6; ++k)
                            {
                                double a = Math.PI / 6.0 + k * Math.PI / 3.0;
                                pts[k] = new PointF(x + w / 2 + (float)(Math.Cos(a) * w / 2),
                                                    y + h / 2 + (float)(Math.Sin(a) * h / 2));
                            }
                            path.AddPolygon(pts);
                            break;
                        }
                    }

                    // body gradient (light top -> base bottom)
                    using (var br = new LinearGradientBrush(new PointF(x, y), new PointF(x, y + h), light, c))
                        g.FillPath(br, path);
                    // outline
                    using (var pen = new Pen(dark, 5f))
                        g.DrawPath(pen, path);
                    // top-left gloss
                    using (var hb = new SolidBrush(Color.FromArgb(95, 255, 255, 255)))
                        g.FillEllipse(hb, x + w * 0.18f, y + h * 0.12f, w * 0.42f, h * 0.24f);
                }
            }
            bmp.Save(Path.Combine(outDir, "pieces.png"), ImageFormat.Png);
        }
    }

    static void AddRoundRect(GraphicsPath path, float x, float y, float w, float h, float r)
    {
        float d = r * 2f;
        path.AddArc(x, y, d, d, 180, 90);
        path.AddArc(x + w - d, y, d, d, 270, 90);
        path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
        path.AddArc(x, y + h - d, d, d, 90, 90);
        path.CloseFigure();
    }

    // ---------------- audio: 16bit PCM mono WAV ----------------
    const int SR = 22050;

    public static void GenAudio(string outDir)
    {
        Directory.CreateDirectory(outDir);

        // clear: short rising sweep
        WriteWav(Path.Combine(outDir, "clear.wav"), Make(0.12, t =>
            Math.Sin(2 * Math.PI * (880 * t + 440 * t * t)) * Math.Exp(-t * 18) * 0.55));

        // combo: brighter rising blip
        WriteWav(Path.Combine(outDir, "combo.wav"), Make(0.18, t =>
            Math.Sin(2 * Math.PI * (1400 * t + 900 * t * t)) * Math.Exp(-t * 10) * 0.55));

        // invalid: low square buzz
        WriteWav(Path.Combine(outDir, "invalid.wav"), Make(0.20, t =>
            Math.Sign(Math.Sin(2 * Math.PI * 150 * t)) * Math.Exp(-t * 8) * 0.25));

        // win: C5-E5-G5-C6 arpeggio
        double[] arp = { 523.25, 659.25, 783.99, 1046.5 };
        WriteWav(Path.Combine(outDir, "win.wav"), Make(0.72, t =>
        {
            int idx = (int)(t / 0.15);
            if (idx > 3) return 0.0;
            double lt = t - idx * 0.15;
            return Math.Sin(2 * Math.PI * arp[idx] * lt) * Math.Exp(-lt * 9) * 0.5 * Math.Min(1.0, lt * 200);
        }));

        // bgm: 8s loop, 120BPM (0.25s per step, 32 steps), pentatonic melody + bass roots
        double[] seq = {
            523.25, 659.25, 783.99, 659.25, 880.00, 783.99, 659.25, 523.25,
            587.33, 659.25, 783.99, 880.00, 783.99, 659.25, 587.33, 523.25,
        };
        double[] roots = { 130.81, 110.00, 87.31, 98.00 }; // C3 A2 F2 G2, 1s per bar
        WriteWav(Path.Combine(outDir, "bgm.wav"), Make(8.0, t =>
        {
            int step = (int)(t / 0.25);
            double lt = t - step * 0.25;
            double f = seq[step % 16];
            double env = Math.Exp(-lt * 6) * Math.Min(1.0, lt * 80);
            double mel = (Math.Sin(2 * Math.PI * f * lt) + 0.25 * Math.Sin(2 * Math.PI * f * 2 * lt)) * env * 0.20;

            int bar = (int)t;           // 1s per bar
            double blt = t - bar;
            double root = roots[bar % 4];
            double bass = Math.Sin(2 * Math.PI * root * blt) * Math.Exp(-blt * 1.4) * 0.16;
            return mel + bass;
        }));
    }

    static double[] Make(double seconds, Func<double, double> f)
    {
        int n = (int)(seconds * SR);
        var d = new double[n];
        for (int i = 0; i < n; ++i) d[i] = f((double)i / SR);
        return d;
    }

    static void WriteWav(string path, double[] data)
    {
        int dataLen = data.Length * 2;
        using (var fs = new FileStream(path, FileMode.Create, FileAccess.Write))
        using (var w = new BinaryWriter(fs))
        {
            w.Write(System.Text.Encoding.ASCII.GetBytes("RIFF"));
            w.Write(36 + dataLen);
            w.Write(System.Text.Encoding.ASCII.GetBytes("WAVE"));
            w.Write(System.Text.Encoding.ASCII.GetBytes("fmt "));
            w.Write(16);
            w.Write((short)1);        // PCM
            w.Write((short)1);        // mono
            w.Write(SR);
            w.Write(SR * 2);          // byte rate
            w.Write((short)2);        // block align
            w.Write((short)16);       // bits
            w.Write(System.Text.Encoding.ASCII.GetBytes("data"));
            w.Write(dataLen);
            for (int i = 0; i < data.Length; ++i)
            {
                double v = data[i];
                if (v > 1.0) v = 1.0;
                if (v < -1.0) v = -1.0;
                w.Write((short)(v * 32767.0));
            }
        }
    }
}
'@

Add-Type -TypeDefinition $cs -ReferencedAssemblies System.Drawing, System.Core
[GenAssets]::GenTextures($texDir)
[GenAssets]::GenAudio($audDir)

Write-Output "generated:"
Get-ChildItem $texDir, $audDir -File | Where-Object { $_.Extension -in '.png', '.wav' } |
  ForEach-Object { "  {0,-14} {1,8} bytes" -f $_.Name, $_.Length }
