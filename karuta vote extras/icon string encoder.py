import base64
import io
import lzma
from PIL import Image

# Replace with your image filename (e.g., 'logo.png' or 'icon.ico')
INPUT_FILE = "your_icon.png"

# 1. Resize cleanly to 64x64 and quantize to an exact 4-color palette (preserves crisp edges)
img = Image.open(INPUT_FILE).convert("RGBA").resize((64, 64), Image.Resampling.LANCZOS)
img_indexed = img.quantize(colors=4, method=Image.Quantize.FASTOCTREE)

# 2. Save as a PNG-compressed ICO in memory
buf = io.BytesIO()
img_indexed.save(buf, format="ICO", sizes=[(64, 64)])

# 3. Compress with LZMA and encode with Base85
encoded_str = base64.b85encode(lzma.compress(buf.getvalue(), preset=9)).decode("ascii")
print("\nCopy this string into ICON_B85_DATA:\n")
print(encoded_str)
