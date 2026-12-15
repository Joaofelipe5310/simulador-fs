import pandas as pd
import matplotlib.pyplot as plt
import numpy as np
import os

os.makedirs("graficos", exist_ok=True)
df = pd.read_csv("resultados/metricas_simulacao.csv")

plt.rcParams.update({
    "font.size": 10,
    "axes.titlesize": 11,
    "axes.labelsize": 10,
    "figure.dpi": 150
})

cores = {"FAT": "#d9534f", "EXT": "#2e7d32", "NTFS": "#1976d2"}
sistemas = ["FAT", "EXT", "NTFS"]

base = df[df["cenario"] == "base"].set_index("sistema").loc[sistemas]

fig, axes = plt.subplots(1, 5, figsize=(16, 3.6))
metricas_base = [
    ("frag_int_media", "frag_int_dp", "Frag. Interna\n(bytes/arquivo)"),
    ("frags_arq_media", "frags_arq_dp", "Fragmentos\npor arquivo"),
    ("perc_frag_media", "perc_frag_dp", "Arquivos\nfragmentados (%)"),
    ("saltos_media", "saltos_dp", "Saltos por\nleitura de arquivo"),
    ("metadados_kib_media", "metadados_kib_dp", "Metadados\n(KiB)")
]

for ax, (col_m, col_d, titulo) in zip(axes, metricas_base):
    vals = base[col_m].values
    errs = base[col_d].values
    bars = ax.bar(sistemas, vals, yerr=errs, capsize=4, color=[cores[s] for s in sistemas], alpha=0.9)
    ax.set_title(titulo, fontweight="bold")
    ax.grid(axis="y", linestyle="--", alpha=0.4)
    for bar, v in zip(bars, vals):
        ax.text(bar.get_x() + bar.get_width()/2, bar.get_height(), f"{v:.1f}", ha="center", va="bottom", fontsize=8)

plt.tight_layout()
plt.savefig("graficos/comparativo_base.png", bbox_inches="tight")
plt.close()

fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11, 4))

oc_df = df[df["cenario"].isin(["ocupacao_50", "ocupacao_70", "ocupacao_90"])]
ocupacoes = [50, 70, 90]
x = np.arange(len(ocupacoes))
w = 0.25

for idx, s in enumerate(sistemas):
    sub = oc_df[oc_df["sistema"] == s].sort_values("ocupacao_perc")
    ax1.bar(x + (idx - 1)*w, sub["frags_arq_media"], yerr=sub["frags_arq_dp"], width=w, capsize=3, label=s, color=cores[s])

ax1.set_xticks(x)
ax1.set_xticklabels(["50%", "70%", "90%"])
ax1.set_xlabel("Ocupação do Disco")
ax1.set_ylabel("Fragmentos por arquivo")
ax1.set_title("Fragmentação Externa vs. Ocupação", fontweight="bold")
ax1.legend()
ax1.grid(axis="y", linestyle="--", alpha=0.4)

cl_df = df[df["cenario"].isin(["cluster_1", "cluster_4", "cluster_16", "cluster_64"])]
clusters = [1, 4, 16, 64]
x2 = np.arange(len(clusters))

for idx, s in enumerate(sistemas):
    sub = cl_df[cl_df["sistema"] == s].sort_values("cluster_kib")
    ax2.bar(x2 + (idx - 1)*w, sub["frag_int_media"], yerr=sub["frag_int_dp"], width=w, capsize=3, label=s, color=cores[s])

ax2.set_xticks(x2)
ax2.set_xticklabels(["1 KiB", "4 KiB", "16 KiB", "64 KiB"])
ax2.set_xlabel("Tamanho do Cluster")
ax2.set_ylabel("Fragmentação Interna (bytes/arquivo)")
ax2.set_title("Fragmentação Interna vs. Tamanho do Cluster", fontweight="bold")
ax2.legend()
ax2.grid(axis="y", linestyle="--", alpha=0.4)

plt.tight_layout()
plt.savefig("graficos/variacao_parametros.png", bbox_inches="tight")
plt.close()
print("Graficos gerados com sucesso em graficos/!")
