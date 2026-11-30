namespace MacroShell;

/* What the overlay draws, as the engine sent it. The shell never reads the
   profile for this: the native radial frame (type 9) is the whole truth. Lit is 0-based, -1 for none. Stamp is the QPC
   of the trigger down, 0 when unknown. Why is the close reason. */
sealed record RadialView
{
    public bool Open { get; init; }
    public string Mode { get; init; } = "keys";
    public int SlotCount { get; init; }
    public int Lit { get; init; } = -1;
    public string At { get; init; } = "center";
    public string Why { get; init; } = "";
    public int Size { get; init; } = 340;
    public int Opacity { get; init; } = 88;
    public uint Seq { get; init; }
    public long Stamp { get; init; }
    public string Id { get; init; } = "";
    public string Name { get; init; } = "";
    public string Prev { get; init; } = "";
    public string Next { get; init; } = "";
    public string[] Labels { get; init; } = Array.Empty<string>();

    public const int SizeMin = 200;
    public const int SizeMax = 600;
    public const int OpacityMin = 40;
    public const int OpacityMax = 100;

    /* engine_radial_why_name. No slot reads dead-zone for flick. */
    public static string WhyName(int why, string mode) => why switch
    {
        1 => "played",
        2 => "playing",
        3 => "refused",
        4 => mode == "flick" ? "dead-zone" : "no-slot",
        5 => "empty-slot",
        6 => "focus",
        7 => "disabled",
        8 => "profile",
        9 => "stop",
        _ => "none"
    };

    /* Sizes and opacity out of range are clamped, as the engines do. */
    public RadialView Clamped() => this with
    {
        Size = Math.Clamp(Size, SizeMin, SizeMax),
        Opacity = Math.Clamp(Opacity, OpacityMin, OpacityMax),
        SlotCount = Math.Clamp(SlotCount, 0, 8),
        Lit = Lit >= 0 && Lit < Math.Clamp(SlotCount, 0, 8) ? Lit : -1
    };
}
