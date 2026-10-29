"""
Gera as imagens da cabeça modular a partir dos STL, para a documentação.

Uso:  python3 renderizar.py [saida_dir]
Requer: pip install trimesh numpy matplotlib
Saída: cabeca-modular-iso.png, cabeca-modular-perfil.png, cabeca-modular-topo.png
       e cabeca-modular-vistas.png (as três lado a lado), em docs/img/ por padrão.
"""
import sys
from pathlib import Path

import numpy as np
import trimesh
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection

AQUI = Path(__file__).resolve().parent
SAIDA = Path(sys.argv[1]) if len(sys.argv) > 1 else AQUI.parent.parent / "docs" / "img"
SAIDA.mkdir(parents=True, exist_ok=True)

COR = np.array([0.18, 0.55, 0.78])      # azul PLA
LUZ = np.array([0.4, -0.6, 0.7]); LUZ /= np.linalg.norm(LUZ)


def desenhar(ax, malha, elev, azim, titulo):
    tri = malha.vertices[malha.faces]
    normais = malha.face_normals
    sombra = 0.45 + 0.55 * np.clip(normais @ LUZ, 0, 1)
    cores = np.clip(COR[None, :] * sombra[:, None], 0, 1)
    col = Poly3DCollection(tri, facecolors=cores, edgecolors=(0, 0, 0, 0.08), linewidths=0.15)
    ax.add_collection3d(col)
    lim = malha.bounds
    centro = lim.mean(axis=0)
    ext = lim[1] - lim[0]
    ax.set_xlim(centro[0] - ext[0] / 2, centro[0] + ext[0] / 2)
    ax.set_ylim(centro[1] - ext[1] / 2, centro[1] + ext[1] / 2)
    ax.set_zlim(centro[2] - ext[2] / 2, centro[2] + ext[2] / 2)
    ax.set_box_aspect(tuple(ext), zoom=1.25 if elev not in (0, 90) else 1.45)
    ax.set_proj_type("ortho")
    ax.view_init(elev=elev, azim=azim)
    ax.set_axis_off()
    ax.set_title(titulo, fontsize=13, pad=4, color="#333")


def main():
    malha = trimesh.load(AQUI / "cabeca_modular_vaso1.stl", force="mesh")
    # O STL vem deitado para impressão (face da frente no plano Y=0).
    # Levanta a peça para a posição de uso: Z para cima, X para o centro do vaso.
    malha.apply_transform(trimesh.transformations.rotation_matrix(np.radians(-90), [1, 0, 0]))
    vistas = [
        ("iso", 32, -40, "Vista isométrica"),
        ("perfil", 0, -90, "Perfil (parede do vaso à esquerda)"),
        ("topo", 90, -90, "Topo"),
    ]
    for nome, elev, azim, titulo in vistas:
        fig = plt.figure(figsize=(6, 6), dpi=160)
        ax = fig.add_subplot(111, projection="3d")
        desenhar(ax, malha, elev, azim, titulo)
        fig.tight_layout()
        fig.savefig(SAIDA / f"cabeca-modular-{nome}.png", facecolor="white", bbox_inches="tight", pad_inches=0.15)
        plt.close(fig)
    fig = plt.figure(figsize=(15, 5.2), dpi=160)
    for i, (nome, elev, azim, titulo) in enumerate(vistas, 1):
        ax = fig.add_subplot(1, 3, i, projection="3d")
        desenhar(ax, malha, elev, azim, titulo)
    fig.suptitle("Cabeça modular do vaso (v2) — encaixe em C na borda, luva do sensor e braço com saída de água",
                 fontsize=12, color="#333")
    fig.tight_layout()
    fig.savefig(SAIDA / "cabeca-modular-vistas.png", facecolor="white", bbox_inches="tight", pad_inches=0.2)
    print("imagens em", SAIDA)
    print("dimensões (mm):", np.round(malha.extents, 1), "triângulos:", len(malha.faces))


if __name__ == "__main__":
    main()
