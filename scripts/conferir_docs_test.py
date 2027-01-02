"""python3 scripts/conferir_docs_test.py"""
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
import conferir_docs  # noqa: E402

WORKFLOW = """name: Testes
on:
  pull_request:

jobs:
  testes:
    runs-on: ubuntu-latest
  harness:
    runs-on: ubuntu-latest
  ok:
    name: Testes OK
    needs: [testes, harness]
    if: always()
"""
CENARIO = "**Cenário: soma**\n\n- Dado dois itens\n- Quando somo\n- Então vejo o total\n- Teste: {}\n"


class Conferir(unittest.TestCase):
    def setUp(self):
        pasta = tempfile.TemporaryDirectory()
        self.addCleanup(pasta.cleanup)
        self.raiz = Path(pasta.name)
        subprocess.run(["git", "init", "-q"], cwd=self.raiz, check=True)

    def problemas(self, **arquivos):
        """Os nomes vêm com __ no lugar da barra e _ no lugar do ponto da extensão."""
        for nome, texto in arquivos.items():
            pasta, _, ultimo = nome.replace("__", "/").rpartition("/")
            destino = self.raiz / pasta / ".".join(ultimo.rsplit("_", 1))
            destino.parent.mkdir(parents=True, exist_ok=True)
            destino.write_text(texto, encoding="utf-8")
        return conferir_docs.conferir(self.raiz)[0]

    def test_link_para_arquivo_e_titulo(self):
        self.assertEqual([], self.problemas(A_md="[b](B.md#dois-nomes) [fora](https://exemplo.com)\n`[x](nada.md)`", B_md="## Dois nomes\n"))
        self.assertEqual(2, len(self.problemas(A_md="[b](B.md#outro) [c](C.md)")))

    def test_cenario_cita_um_teste_que_existe(self):
        for citado in ("`tests/soma.test.js`", "`tests/soma.test.js › soma dois itens`", "`soma dois itens`"):
            with self.subTest(citado):
                self.assertEqual([], self.problemas(docs__SPEC_md=CENARIO.format(citado), **{"tests__soma.test_js": "test('soma dois itens', () => {})"}))
        for citado in ("`tests/soma.test.js › outro`", "`tests/nada.js`", "`some dois`", "depois"):
            with self.subTest(citado):
                self.assertEqual(1, len(self.problemas(docs__SPEC_md=CENARIO.format(citado))))

    def test_cenario_cita_classe_e_metodo(self):
        codigo = {"tests__test_soma_py": "class Soma:\n    def test_dois(self): ..."}
        for citado in ("`Soma.test_dois`", "`tests/test_soma.py::Soma::test_dois`"):
            with self.subTest(citado):
                self.assertEqual([], self.problemas(docs__SPEC_md=CENARIO.format(citado), **codigo))
        self.assertEqual(1, len(self.problemas(docs__SPEC_md=CENARIO.format("`Soma.test_tres`"))))

    def test_cenario_com_o_teste_a_escrever_so_e_listado(self):
        self.assertEqual([], self.problemas(docs__SPEC_md=CENARIO.format("a escrever, na F1")))
        self.assertEqual(["soma"], conferir_docs.conferir(self.raiz)[1])

    def test_falha_tratada_ou_de_etapa_pronta_sai_do_FALHAS(self):
        plano = "### F1 — Base\n- [x] 1. Cenários\n- [ ] 2. Código\n\n### F2 — Resto\n- [x] 1. Tudo\n"
        self.assertEqual([], self.problemas(docs__PLANO_md=plano, docs__FALHAS_md="### F1, etapa 2, tentativa 1: FALHOU\n"))
        for texto in ("### F1, etapa 1, tentativa 1: FALHOU\n", "### F2, tentativa 3: FALHOU\n", "### F9, tentativa 1: FALHOU\n", "- **X.** Y. *Hoje:* Z.\n"):
            with self.subTest(texto):
                self.assertEqual(1, len(self.problemas(docs__FALHAS_md=texto)))

    def test_sobra_de_modelo(self):
        self.assertEqual(1, len(self.problemas(A_md="Projeto <<NOME>>")))
        self.assertEqual([], self.problemas(A_md="if a <<B: ${{ x }}"))

    def test_hook_que_nao_existe(self):
        ligado = '{"hooks": {"PreToolUse": [{"hooks": [{"type": "command", "command": "python3", "args": ["${CLAUDE_PROJECT_DIR}/.claude/hooks/a.py"]}]}]}}'
        self.assertEqual(1, len(self.problemas(**{".claude__settings_json": ligado})))
        self.assertEqual([], self.problemas(**{".claude__hooks__a_py": ""}))

    def test_resultado_unico(self):
        nome = ".github__workflows__testes_yml"
        self.assertEqual([], self.problemas(**{nome: WORKFLOW}))
        for antes, depois in (("[testes, harness]", "[testes]"), ("    if: always()\n", ""), ("  pull_request:\n", "  push:\n"),
                              ("  pull_request:\n", "  pull_request:\n    paths: [src]\n")):
            with self.subTest(depois):
                self.assertEqual(1, len(self.problemas(**{nome: WORKFLOW.replace(antes, depois)})))


if __name__ == "__main__":
    unittest.main()
