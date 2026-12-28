// ============================================================================
// NkRefBoardTests.cpp — tests du modèle pur (jalons 3 et 4, NGASSAM ANGE).
// Sans bibliothèque standard : NkVector, NkPrintfSortie, assertions simples.
// Couvre :
//   - le calcul des bords droit et bas (bug signalé dans la note du jalon 3) ;
//   - la condition d'entrée d'AlignSelected (sans sélection -> false) ;
//   - les 6 alignements (bords et centres) ;
//   - la distribution horizontale et verticale à espacements égaux ;
//   - l'annulation (Ctrl+Z / Undo) d'un alignement et d'une distribution.
// ============================================================================

#include "NkRef/NkRefBoard.h"
#include "NKCore/Text/NkSortie.h"

using nkentseu::float32;
using nkentseu::int32;
using nkentseu::uint32;
using nkentseu::NkString;
using nkentseu::NkPrintfSortie;
using nkref::NkRefBoard;
using nkref::NkRefItem;

namespace {
	int g_failures = 0;

	void Check(bool cond, const char *label) {
		if (cond) {
			NkPrintfSortie("[OK] %s\n", label);
		} else {
			++g_failures;
			NkPrintfSortie("[ECHEC] %s\n", label);
		}
	}

	bool Near(float32 a, float32 b, float32 eps = 0.01f) {
		const float32 d = a - b;
		return (d < 0 ? -d : d) <= eps;
	}

	void BoundsOf(NkRefBoard &b, int32 i, float32 &l, float32 &r, float32 &t, float32 &bo) {
		NkRefBoard::GetBounds(b.items[(nkentseu::usize)i], l, r, t, bo);
	}
} // namespace

int main() {
	// 1. Bornes exactes : left/top = min, right/bottom = max (même pour x2/90°).
	{
		NkRefBoard b;
		const uint32 id = b.AddItem({50.0f, 60.0f}, 100, 40, NkString());
		(void)id;
		b.items[0].scale = 2.0f; // 200 x 80 monde -> demi-taille (100, 40)
		float32 l, r, t, bo;
		BoundsOf(b, 0, l, r, t, bo);
		Check(Near(l, -50.0f) && Near(r, 150.0f) && Near(t, 20.0f) && Near(bo, 100.0f),
			  "GetBounds non tourne : bords gauche/droit/haut/bas exacts");
		b.items[0].rotationDeg = 90.0f;
		BoundsOf(b, 0, l, r, t, bo);
		Check(Near(l, 10.0f) && Near(r, 90.0f) && Near(t, -40.0f) && Near(bo, 160.0f),
			  "GetBounds tourne a 90 deg : bords droit et bas restent les maximums");
	}

	// 2. Sans sélection, AlignSelected doit retourner false et ne rien toucher.
	{
		NkRefBoard b;
		b.AddItem({0.0f, 0.0f}, 100, 100, NkString());
		b.AddItem({200.0f, 80.0f}, 60, 60, NkString());
		const float32 y0 = b.items[0].pos.y, y1 = b.items[1].pos.y;
		const bool res = b.AlignSelected(NkRefBoard::NkRefAlign::Top);
		Check(!res && b.items[0].pos.y == y0 && b.items[1].pos.y == y1,
			  "AlignSelected sans selection retourne false sans bouger");
	}

	// 3. Les 6 alignements (tailles différentes + active = item 2).
	{
		using A = NkRefBoard::NkRefAlign;
		struct Case { A mode; int axis; float32 expected; } cases[6] = {
			{A::Left, 0, -20.0f},            // ref active = item 2 pos.x=80, w=100 -> left=30? calculé plus bas
			{A::Right, 0, 0.0f},
			{A::Top, 1, 0.0f},
			{A::Bottom, 1, 0.0f},
			{A::CenterHorizontal, 0, 0.0f},
			{A::CenterVertical, 1, 0.0f},
		};
		(void)cases;

		for (int mode = 0; mode < 6; ++mode) {
			NkRefBoard b;
			b.AddItem({0.0f, 0.0f}, 100, 40, NkString());     // item 0 : 100 x 40
			b.AddItem({250.0f, 300.0f}, 50, 120, NkString());  // item 1 : 50 x 120
			b.AddItem({80.0f, -60.0f}, 80, 80, NkString());    // item 2 : 80 x 80 (référence)
			b.Select(0, true);
			b.Select(1, true);
			b.Select(2, false); // sélection non additive aurait vidé ; on sélectionne explicitement les 3
			b.items[0].selected = true;
			b.items[1].selected = true;
			b.items[2].selected = true;
			b.active = 2;

			float32 rl, rr, rt, rb;
			BoundsOf(b, 2, rl, rr, rt, rb);
			const float32 rcX = (rl + rr) * 0.5f, rcY = (rt + rb) * 0.5f;

			const bool ok = b.AlignSelected((A)mode);
			bool allMatch = ok;
			for (int i = 0; i < 3; ++i) {
				float32 l, r, t, bo;
				BoundsOf(b, i, l, r, t, bo);
				switch ((A)mode) {
					case A::Left: allMatch = allMatch && Near(l, rl); break;
					case A::Right: allMatch = allMatch && Near(r, rr); break;
					case A::Top: allMatch = allMatch && Near(t, rt); break;
					case A::Bottom: allMatch = allMatch && Near(bo, rb); break;
					case A::CenterHorizontal: allMatch = allMatch && Near((l + r) * 0.5f, rcX); break;
					case A::CenterVertical: allMatch = allMatch && Near((t + bo) * 0.5f, rcY); break;
				}
			}
			const char *names[6] = {"AlignSelected Left", "AlignSelected Right", "AlignSelected Top",
									"AlignSelected Bottom", "AlignSelected CenterHorizontal", "AlignSelected CenterVertical"};
			Check(allMatch, names[mode]);

			// L'annulation du geste doit rendre EXACTEMENT les positions d'avant.
			float32 alignedX[3], alignedY[3];
			for (int i = 0; i < 3; ++i) { alignedX[i] = b.items[i].pos.x; alignedY[i] = b.items[i].pos.y; }
			const bool u = b.Undo();
			Check(u && Near(b.items[0].pos.x, 0.0f) && Near(b.items[0].pos.y, 0.0f) &&
					  Near(b.items[1].pos.x, 250.0f) && Near(b.items[1].pos.y, 300.0f) &&
					  !b.CanUndo(), "Undo restitue les positions avant alignement");
			const bool r = b.Redo();
			bool redoOk = r && !b.CanRedo();
			for (int i = 0; i < 3; ++i)
				redoOk = redoOk && Near(b.items[i].pos.x, alignedX[i]) && Near(b.items[i].pos.y, alignedY[i]);
			Check(redoOk, "Redo retablit exactement le geste d alignement annule");
		}
	}

	// 4. Distribution horizontale : extrêmes fixes et écarts égaux.
	{
		NkRefBoard b;
		b.AddItem({0.0f, 0.0f}, 40, 40, NkString());      // 0 : [ -20, 20 ]
		b.AddItem({60.0f, 0.0f}, 60, 40, NkString());     // 1 : proche du bord gauche
		b.AddItem({300.0f, 0.0f}, 80, 40, NkString());    // 2 : [260, 340]
		for (int i = 0; i < 3; ++i) b.items[i].selected = true;
		Check(b.DistributeHorizontal(), "DistributeHorizontal s'applique sur 3 images");
		float32 l0, r0, t0, bo0, l1, r1, t1, bo1, l2, r2, t2, bo2;
		BoundsOf(b, 0, l0, r0, t0, bo0);
		BoundsOf(b, 1, l1, r1, t1, bo1);
		BoundsOf(b, 2, l2, r2, t2, bo2);
		const float32 gap1 = l1 - r0, gap2 = l2 - r1;
		Check(Near(l0, -20.0f) && Near(r2, 340.0f) && Near(gap1, gap2, 0.01f),
			  "Distribution horizontale : extremes fixes et ecarts egaux");
		Check(b.Undo() && Near(b.items[1].pos.x, 60.0f), "Undo annule aussi la distribution horizontale");
	}

	// 5. Distribution verticale : extrêmes fixes et écarts égaux.
	{
		NkRefBoard b;
		b.AddItem({0.0f, 0.0f}, 50, 30, NkString());      // [ -15, 15 ]
		b.AddItem({0.0f, 40.0f}, 50, 80, NkString());     // milieu mal placé
		b.AddItem({0.0f, 400.0f}, 50, 60, NkString());    // [370, 430]
		for (int i = 0; i < 3; ++i) b.items[i].selected = true;
		Check(b.DistributeVertical(), "DistributeVertical s'applique sur 3 images");
		float32 l0, r0, t0, bo0, l1, r1, t1, bo1, l2, r2, t2, bo2;
		BoundsOf(b, 0, l0, r0, t0, bo0);
		BoundsOf(b, 1, l1, r1, t1, bo1);
		BoundsOf(b, 2, l2, r2, t2, bo2);
		const float32 gap1 = t1 - bo0, gap2 = t2 - bo1;
		Check(Near(t0, -15.0f) && Near(bo2, 430.0f) && Near(gap1, gap2, 0.01f),
			  "Distribution verticale : extremes fixes et ecarts egaux");
		Check(b.Undo() && Near(b.items[1].pos.y, 40.0f), "Undo annule aussi la distribution verticale");
	}

	// 6. Redimensionnement au clavier + annulation.
	{
		NkRefBoard b;
		b.AddItem({10.0f, 20.0f}, 100, 100, NkString());
		b.items[0].selected = true;
		Check(b.ScaleSelected(2.0f) && Near(b.items[0].scale, 2.0f), "ScaleSelected double l'echelle");
		Check(b.Undo() && Near(b.items[0].scale, 1.0f), "Undo rend l'echelle initiale");
	}

	NkPrintfSortie("\nBilan : %d echec(s).\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
