# Gera a versão do firmware a cada compilação (PlatformIO, extra_scripts pre:).
# Formato: <base>+<commit>[-mod], por exemplo 0.9.0+5bb6165 ou 0.9.0+5bb6165-mod.
#   base   = custom_versao_base no platformio.ini (subir à mão a cada entrega)
#   commit = commit atual do Git; "-mod" quando há alteração não commitada no firmware
# A data/hora UTC da compilação vai em MC_FIRMWARE_COMPILADO.
# Sem Git disponível, a versão fica <base>+semgit.
import subprocess
from datetime import datetime, timezone

Import("env")  # noqa: F821  (injetado pelo PlatformIO)


def git(*args):
    return subprocess.run(["git", *args], cwd=env.subst("$PROJECT_DIR"), capture_output=True,  # noqa: F821
                          text=True, check=True).stdout.strip()


base = env.GetProjectOption("custom_versao_base", "0.0.0")  # noqa: F821
try:
    commit = git("rev-parse", "--short=7", "HEAD")
    sujo = git("status", "--porcelain", "--", ".") != ""
    versao = f"{base}+{commit}{'-mod' if sujo else ''}"
except Exception:
    versao = f"{base}+semgit"
compilado = datetime.now(timezone.utc).strftime("%Y-%m-%d %H:%MZ")

env.Append(CPPDEFINES=[  # noqa: F821
    ("MC_FIRMWARE_VERSAO", env.StringifyMacro(versao)),  # noqa: F821
    ("MC_FIRMWARE_COMPILADO", env.StringifyMacro(compilado)),  # noqa: F821
])
print(f"[versao] firmware {versao}, compilado {compilado}")
