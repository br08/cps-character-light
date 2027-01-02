"""python3 .claude/skills/release/release_test.py. Num repositório de mentira, com um build.sh de mentira: não publica nem usa a rede."""
import contextlib
import io
import json
import os
import subprocess
import tempfile
import unittest
from datetime import date, timedelta
from pathlib import Path

import release

PLUGIN = 'id = "character_light"\nversion = "{}"\nmin_cps_version = "1.2.0"\n'
CHANGELOG = "# Versões\n\n## 1.1.0 — {}\n\n- **Novo:** a luz pisca.\n\n## 1.0.0 — 2026-12-26\n\n- A primeira.\n"
PLANO = "# Plano\n\n## Pendências\n\n### Ver no jogo\n\n{}\n\n## Outra parte\n\n- [ ] isto não é do jogo\n"
BUILD = """#!/usr/bin/env python3
import os, zipfile
os.makedirs("build", exist_ok=True)
with zipfile.ZipFile("build/character_light.cps", "w") as z:
    for nome in ("plugin.toml", "character_light.dll", "LICENSE", "THIRD_PARTY_NOTICES.md"):
        z.writestr(nome, open("plugin.toml").read() if nome == "plugin.toml" else "x")
"""
GH = """#!/usr/bin/env python3
import os, shutil, sys
shutil.copy(os.environ["PUBLICADO"], os.path.join(sys.argv[sys.argv.index("--dir") + 1], "character_light.cps"))
"""


class Release(unittest.TestCase):
    def setUp(self):
        pasta = tempfile.TemporaryDirectory()
        self.addCleanup(pasta.cleanup)
        base = Path(os.path.realpath(pasta.name))
        self.raiz, bin_ = base / "projeto", base / "bin"
        bin_.mkdir()
        (bin_ / "gh").write_text(GH)
        (bin_ / "gh").chmod(0o755)
        antes = dict(os.environ)
        self.addCleanup(lambda: (os.environ.clear(), os.environ.update(antes)))
        os.environ.update(PATH=f"{bin_}:{antes['PATH']}", GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_SYSTEM=os.devnull, PUBLICADO=str(base / "publicado.cps"),
                          GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@example.com", GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@example.com")
        subprocess.run(["git", "init", "-q", "--bare", "-b", "main", str(base / "github")], check=True)
        subprocess.run(["git", "init", "-q", "-b", "main", str(self.raiz)], check=True)
        self.git("remote", "add", "origin", str(base / "github"))
        self.escrever("plugin.toml", PLUGIN.format("1.0.0"))
        self.escrever(".gitignore", "build/\n")
        self.escrever("build.sh", BUILD)
        (self.raiz / "build.sh").chmod(0o755)
        self.escrever("CHANGELOG.md", CHANGELOG.format(date.today()))
        self.escrever("docs/PLANO.md", PLANO.format("Nada, por enquanto."))
        self.enviar()
        self.git("tag", "v1.0.0")
        self.git("push", "-q", "origin", "v1.0.0")
        self.escrever("plugin.toml", PLUGIN.format("1.1.0"))
        self.enviar()

    def git(self, *args):
        return subprocess.run(["git", *args], cwd=self.raiz, check=True, capture_output=True, text=True).stdout.strip()

    def escrever(self, nome, texto):
        (self.raiz / nome).parent.mkdir(parents=True, exist_ok=True)
        (self.raiz / nome).write_text(texto, encoding="utf-8")

    def enviar(self):
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "x")
        self.git("push", "-q", "origin", "main")

    def ensaiar(self):
        saida = io.StringIO()
        with contextlib.redirect_stdout(saida):
            release.ensaiar(self.raiz)
        return saida.getvalue()

    def impede(self, parte):
        with self.assertRaises(SystemExit) as erro:
            self.ensaiar()
        self.assertIn(parte, str(erro.exception))
        self.assertFalse((self.raiz / release.RESUMO).exists())

    def test_ensaio(self):
        saida = self.ensaiar()
        self.assertIn("v1.1.0", saida)
        notas = (self.raiz / release.NOTAS).read_text(encoding="utf-8")
        self.assertIn("a luz pisca", notas)
        self.assertNotIn("A primeira", notas)
        self.assertIn("(Custom Plugin System) 1.2.0 ou mais novo", notas)

    def test_a_tag_ja_existe(self):
        self.escrever("plugin.toml", PLUGIN.format("1.0.0"))
        self.enviar()
        self.impede("a tag v1.0.0 já existe")

    def test_a_tag_so_existe_no_github(self):
        self.git("push", "-q", "origin", "HEAD:refs/tags/v1.1.0")
        self.impede("a tag v1.1.0 já existe")

    def test_versao_menor_que_a_ultima(self):
        self.escrever("plugin.toml", PLUGIN.format("0.9.0"))
        self.enviar()
        self.impede("é menor que a última, v1.0.0")

    def test_versao_com_dez(self):
        self.git("push", "-q", "origin", "HEAD:refs/tags/v1.0.10")
        self.ensaiar()  # 1.1.0 vem depois de 1.0.10

    def test_sem_changelog(self):
        self.escrever("CHANGELOG.md", "# Versões\n")
        self.enviar()
        self.impede("não tem a seção")

    def test_changelog_no_futuro_ou_vazio(self):
        self.escrever("CHANGELOG.md", CHANGELOG.format(date.today() + timedelta(days=2)))
        self.enviar()
        self.impede("está no futuro")
        self.escrever("CHANGELOG.md", f"## 1.1.0 — {date.today()}\n\nUm texto.\n")
        self.enviar()
        self.impede("não lista nenhuma mudança")

    def test_falta_ver_no_jogo(self):
        self.escrever("docs/PLANO.md", PLANO.format("- [x] o F9\n- [ ] o ângulo, girando a câmera"))
        self.enviar()
        self.impede("falta ver no jogo: o ângulo")

    def test_sem_a_secao_de_pendencias(self):
        self.escrever("docs/PLANO.md", "# Plano\n")
        self.enviar()
        self.impede('a seção "Ver no jogo"')

    def test_mudanca_sem_commit(self):
        self.escrever("plugin.toml", PLUGIN.format("1.2.0"))
        self.impede("há mudanças sem commit")

    def test_fora_da_main(self):
        self.escrever("a.txt", "x")
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "ainda não enviado")
        self.impede("não é o da origin/main")

    def test_build_que_falha(self):
        self.escrever("build.sh", "#!/bin/sh\necho FALHOU a luz; exit 1\n")
        self.enviar()
        self.impede("FALHOU a luz")

    def test_pacote_de_outra_versao(self):
        self.escrever("build.sh", BUILD.replace('open("plugin.toml").read()', repr(PLUGIN.format("1.0.0"))))
        self.enviar()
        self.impede("O .cps é da versão 1.0.0")

    def test_conferir(self):
        self.ensaiar()
        publicado = Path(os.environ["PUBLICADO"])
        publicado.write_bytes((self.raiz / release.PACOTE).read_bytes())
        with self.assertRaises(SystemExit) as erro:
            release.conferir(self.raiz)
        self.assertIn("aponta para nada", str(erro.exception))
        self.git("push", "-q", "origin", "HEAD:refs/tags/v1.1.0")
        with contextlib.redirect_stdout(io.StringIO()) as saida:
            release.conferir(self.raiz)
        self.assertIn("com o mesmo .cps do ensaio", saida.getvalue())
        publicado.write_bytes(b"outro")
        with self.assertRaises(SystemExit) as erro:
            release.conferir(self.raiz)
        self.assertIn("não é o do ensaio", str(erro.exception))

    def test_conferir_com_a_tag_no_commit_errado(self):
        self.ensaiar()
        dados = json.loads((self.raiz / release.RESUMO).read_text())
        self.git("push", "-q", "origin", "HEAD~1:refs/tags/v1.1.0")
        with self.assertRaises(SystemExit) as erro:
            release.conferir(self.raiz)
        self.assertIn(f"e não para {dados['commit']}", str(erro.exception))


if __name__ == "__main__":
    unittest.main()
