"""Verify the new geometry while protecting the existing rig and ground contact."""
import sys
import unittest
import numpy as np
from make_kim_style import read, assign

SOURCE, CANDIDATE = sys.argv[1:]
sys.argv[1:] = []


class MainCharacterMesh(unittest.TestCase):
    def test_hair_and_jacket_shape_really_change(self):
        old, new = (read(path) for path in (SOURCE, CANDIDATE))
        def get(asset, attr):
            meta, buf = asset
            index = meta['meshes'][0]['primitives'][0]['attributes'][attr]
            return assign(meta, buf, index)
        p, q = (get(asset, 'POSITION') for asset in (old, new))
        x, y, z = p.T
        scalp = (y > 1.70)
        jacket = (y > 1.0) & (y < 1.38) & (abs(x) < .16)
        self.assertGreater(np.quantile((q-p)[scalp, 1], .80), .023, "hair has no lifted silhouette")
        self.assertGreater(np.quantile(abs((q-p)[jacket, 2]), .80), .024, "outerwear still follows the old fitted shape")
        self.assertAlmostEqual(float(q[:,1].min()), float(p[:,1].min()), places=5)
        self.assertTrue(np.isfinite(q).all())
        for attr in ('JOINTS_0', 'WEIGHTS_0', 'TEXCOORD_0'):
            np.testing.assert_array_equal(get(old, attr), get(new, attr))
        self.assertEqual(old[0]['skins'], new[0]['skins'])
        self.assertFalse(new[0].get('animations'), "animation should come from the game")

if __name__ == '__main__':
    unittest.main()
