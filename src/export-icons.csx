using System.IO;
using UndertaleModLib.Util;
EnsureDataLoaded();
var folder = Path.GetFullPath(Path.Combine(Path.GetDirectoryName(FilePath), "../sprites"));
Directory.CreateDirectory(folder);
using (var worker = new TextureWorker())
using (var manifest = new StreamWriter(Path.Combine(folder, "index.tsv"))) {
    for (var i = 0; i < Data.Sprites.Count; i++) {
        var sprite = Data.Sprites[i];
        var tex = sprite.Textures.Count == 0 ? null : sprite.Textures[0]?.Texture;
        if (tex == null) continue;
        worker.ExportAsPNG(tex, Path.Combine(folder, i + ".png"), null, false);
        manifest.WriteLine($"{i}\t{sprite.Name.Content}");
    }
}
