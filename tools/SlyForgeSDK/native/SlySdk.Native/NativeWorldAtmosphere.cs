using System.IO;
using Game = SlySdk.Native.SafeHouseInstallations.Installation;
using World = SlySdk.Native.SafeHouseInstallations.World;

namespace SlySdk.Native;

// Keep atmosphere separate from native object patches. Classic mods map it by
// world record. Guest tests only stage the matching file in their private profile.
internal static partial class SafeHouseNativeWorldProject
{
    private const string AtmosphereRoot = "editor/native-atmosphere/";
    internal const int AtmosphereLimit = GuestAtmosphere.AtmosphereLimit;
    private static string AtmosphereName(World world) => FormattableString.Invariant($"{world.Record}.json");
    internal static string AtmosphereKey(string region, World world) => AtmosphereRoot + region + "/" + AtmosphereName(world);
    private static string AtmosphereKey(Game game, World world) => AtmosphereKey(game.Region,world);

    internal static void RemoveAtmosphere(ProjectArchive archive, Game game, World world)
    {
        CheckRegion(archive,game);
        archive.Entries.Remove(AtmosphereKey(game,world));
    }

    internal static string AtmospherePath(string directory, World world) =>
        Path.Combine(directory, "atmosphere", AtmosphereName(world));

    internal static bool HasAtmosphere(ProjectArchive? archive, Game? game = null, World? world = null)
    {
        if (archive is null) return false;
        if (game != null && world != null) return archive.Entries.ContainsKey(AtmosphereKey(game, world));
        var prefix = game == null ? AtmosphereRoot : AtmosphereRoot + game.Region + "/";
        return archive.Entries.Keys.Any(path => path.StartsWith(prefix, StringComparison.Ordinal));
    }

    private static byte[] CheckAtmosphere(Game game, World world, byte[] bytes)
    {
        if (!game.Worlds.Contains(world)) throw new InvalidDataException($"Unknown world {world.Code}.");
        return ValidateAtmosphere(world,bytes);
    }

    internal static byte[] ValidateAtmosphere(World world, byte[] bytes) =>
        GuestAtmosphere.Check(bytes,world.Record,world.Code);

    internal static byte[]? LoadAtmosphere(ProjectArchive? archive, Game game, World? world)
    {
        if (world == null || archive == null || !archive.Entries.TryGetValue(AtmosphereKey(game, world), out var bytes))
            return null;
        CheckRegion(archive, game);
        return CheckAtmosphere(game, world, bytes);
    }

    internal static IEnumerable<(string Path, byte[] Bytes)> AtmospherePackageEntries(Game game,
        IReadOnlyDictionary<string, byte[]>? files)
    {
        if (files == null) yield break;
        var prefix = AtmosphereRoot + game.Region + "/";
        foreach (var (path, bytes) in files)
        {
            if (!path.StartsWith(prefix, StringComparison.Ordinal)) continue;
            var world = game.Worlds.SingleOrDefault(w => AtmosphereKey(game, w) == path)
                ?? throw new InvalidDataException($"Unknown atmosphere level for {game.Region}: {path}");
            yield return (FormattableString.Invariant($"files/levels/{world.Record}/atmosphere.json"),
                CheckAtmosphere(game, world, bytes));
        }
    }

    internal static byte[]? ReadEditorAtmosphere(Game game, World world, string projectDirectory)
    {
        var directory = CheckProjectDirectory(game, projectDirectory);
        if (!HasProjectDirectory(Path.Combine(directory, "atmosphere"))) return null;
        try { return CheckAtmosphere(game, world, ReadFile(AtmospherePath(directory, world), AtmosphereLimit)); }
        catch (FileNotFoundException) { return null; }
    }

    internal static bool CaptureAtmosphere(ProjectArchive archive, Game game, World world, byte[] bytes)
    {
        CheckRegion(archive, game);
        var key = AtmosphereKey(game, world);
        if (archive.Entries.TryGetValue(key, out var saved) && bytes.AsSpan().SequenceEqual(saved)) return false;
        var entries = archive.Entries.Where(item => item.Key.StartsWith(AtmosphereRoot, StringComparison.Ordinal))
            .ToDictionary(item => item.Key, item => item.Value, StringComparer.Ordinal);
        entries[key] = CheckAtmosphere(game, world, bytes);
        return archive.ReplaceEntries(AtmosphereRoot, entries);
    }

    internal static string WriteAtmosphere(string directory, World world, byte[] bytes)
    {
        var path = AtmospherePath(directory, world);
        var parent = Path.GetDirectoryName(path)!;
        Directory.CreateDirectory(parent);
        CheckLink(parent);
        using var output = new FileStream(path, FileMode.CreateNew, FileAccess.Write, FileShare.None);
        output.Write(bytes);
        return path;
    }
}
