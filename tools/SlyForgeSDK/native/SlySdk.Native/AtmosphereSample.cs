using System.Text.Json.Nodes;
using System.Windows;
using System.Windows.Media;
using static SlySdk.Native.LevelAtmosphere;

namespace SlySdk.Native;

// Small colour reference, not a render of a campaign level. The transfer
// follows uGrade in mod_atmosphere.h. Water animation is left to the game.
internal sealed class AtmosphereSample : FrameworkElement
{
    internal JsonObject Profile { get; set; } = new();

    internal sealed record Grade(double Gain,double Contrast,double Saturation,double Warmth)
    {
        internal static Grade From(JsonObject values) => new(Math.Pow(2,Number(values,"exposure",0)/2.2),
            Number(values,"contrast",1),Number(values,"saturation",1),Number(values,"warmth",0));

        internal Color Apply(Color c)
        {
            double channel(byte n) => (n/255d*Gain-.5)*Contrast+.5;
            double r=channel(c.R), g=channel(c.G), b=channel(c.B);
            double luma=.2126*r+.7152*g+.0722*b;
            byte adjust(double v,double weight) => (byte)Math.Clamp(Math.Round(255*(luma+(v-luma)*Saturation)*(1+Warmth*weight)),0,255);
            return Color.FromArgb(c.A,adjust(r,.12),adjust(g,.015),adjust(b,-.16));
        }
    }

    internal static Color Mix(Color a,Color b,double t)
    {
        byte Blend(byte x,byte y) => (byte)Math.Clamp(Math.Round(x+(y-x)*t),0,255);
        return Color.FromRgb(Blend(a.R,b.R),Blend(a.G,b.G),Blend(a.B,b.B));
    }

    internal static LinearGradientBrush Sea(JsonObject p)
    {
        var grade=Grade.From(p);
        var c=Tint(p,"waterColor",Color.FromRgb(5,89,122));
        var deep=Mix(c,Color.FromRgb(5,23,48),.45);
        var sky=Tint(p,"horizon",Color.FromRgb(87,115,173));
        var top=Mix(c,sky,Number(p,"waterReflection",.42)*.74);
        return new LinearGradientBrush(grade.Apply(top),grade.Apply(deep),90) { Opacity=Number(p,"waterOpacity",.8) };
    }

    internal static LinearGradientBrush Sky(JsonObject p)
    {
        var grade=Grade.From(p);
        double t=Flag(p,"sky") ? Number(p,"skyMix",1) : 0;
        var top=Mix(Color.FromRgb(45,76,108),Tint(p,"zenith",Color.FromRgb(14,24,61)),t);
        var bottom=Mix(Color.FromRgb(117,154,183),Tint(p,"horizon",Color.FromRgb(87,115,173)),t);
        return new LinearGradientBrush(grade.Apply(top),grade.Apply(bottom),90);
    }

    protected override void OnRender(DrawingContext dc)
    {
        var p=Profile;
        var grade=Grade.From(p);
        var w=ActualWidth;
        var h=ActualHeight;
        if (w<10 || h<10) return;
        var bounds=new Rect(0,0,w,h);
        dc.PushClip(new RectangleGeometry(bounds,6,6));
        dc.DrawRectangle(Sky(p),null,bounds);
        var light=Tint(p,"moonColor",Color.FromRgb(191,217,255));
        double moonStrength=Flag(p,"moon")?Number(p,"moonLight",.35):0;
        if (Flag(p,"moon"))
        {
            var centre=new Point(w*(.5+.39*Number(p,"moonYaw",35)/180),h*(.57-.47*Number(p,"moonElevation",25)/90));
            double r=3+Number(p,"moonSize",3);
            var glow=Color.FromArgb((byte)(Math.Min(moonStrength/2,1)*200),light.R,light.G,light.B);
            dc.DrawEllipse(new RadialGradientBrush(glow,Colors.Transparent),null,centre,r*3.4,r*3.4);
            dc.DrawEllipse(new SolidColorBrush(grade.Apply(light)),null,centre,r,r);
        }
        if (Flag(p,"clouds"))
        {
            var colour=new SolidColorBrush(grade.Apply(Color.FromRgb(212,224,237))) { Opacity=Number(p,"cloudDensity",.55)*.34 };
            double cover=Number(p,"cloudCover",.42);
            for (int i=0;i<5;i++)
                dc.DrawEllipse(colour,null,new(w*(i*.24-.02),h*(.18+(i*17%6)*.034)),w*.33*cover,h*cover*.094);
        }
        // Three depth bands make contrast, fog and tint changes legible.
        var haze=Flag(p,"fog") ? Number(p,"fogOpacity",.7)*Math.Min(1,Number(p,"fogDensity",.45)) : 0;
        var fog=Tint(p,"fogColor",Color.FromRgb(115,143,173));
        var far=new SolidColorBrush(grade.Apply(Mix(Color.FromRgb(68,74,102),fog,haze)));
        for(int i=0;i<13;i++)
        {
            double u=(i*17%9)*.018;
            dc.DrawRectangle(far,null,new Rect(w*i/13,h*(.58-u),w/13+1,h*(.22+u)));
        }
        var near=new SolidColorBrush(grade.Apply(Mix(Color.FromRgb(48,46,61),light,moonStrength*.09)));
        dc.DrawRectangle(near,null,new Rect(0,h*.64,w,h*.36));
        if (Flag(p,"water"))
        {
            dc.DrawRectangle(Sea(p),null,new Rect(0,h*.64,w,h*.36));
            var pen=new Pen(new SolidColorBrush(grade.Apply(light)) { Opacity=.12+Number(p,"foam",.6)*.39 },1);
            for (int i=0;i<12;i++)
            {
                double x=w*(i*47%100)/100, y=h*(.68+.021*i);
                dc.DrawLine(pen,new Point(x,y),new Point(x+w*.13,y));
            }
        }
        var stone=new SolidColorBrush(grade.Apply(Mix(Color.FromRgb(143,131,112),light,moonStrength*.14)));
        dc.DrawRectangle(near,null,new Rect(0,h*.80,w*.32,h*.20));
        dc.DrawRectangle(stone,null,new Rect(0,h*.78,w*.32,h*.055));
        dc.DrawRectangle(near,null,new Rect(w*.76,h*.72,w*.24,h*.28));
        dc.DrawRectangle(stone,null,new Rect(w*.76,h*.72,w*.24,h*.055));
        dc.Pop();
    }
}
