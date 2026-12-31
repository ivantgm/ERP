#include "ClassPesquisaRecente.h"
#include "Util.h"
#include <algorithm>

static const size_t LIMITE = 10; // pesquisas guardadas
static const wxString NOME = "Recentes";

ClassPesquisaRecente::ClassPesquisaRecente(const ClassDatabase& database, const wxString& tela)
    : registro(ClassRegistro::CaminhoUsuario(database) + "\\Pesquisa\\" + tela)
{
}

std::vector<wxString> ClassPesquisaRecente::Ler(void)
{
    return registro.LerLista(NOME);
}

std::vector<wxString> ClassPesquisaRecente::Guardar(const wxString& texto)
{
    std::vector<wxString> textos = Ler();
    const wxString procurado = SemAcentos(texto);
    textos.erase(std::remove_if(textos.begin(), textos.end(),
        [&](const wxString& outro) { return outro.empty() || SemAcentos(outro) == procurado; }), textos.end());
    const size_t limite = texto.empty() ? LIMITE : LIMITE - 1; // a vazia nao tira o lugar de outra
    if (textos.size() > limite) {
        textos.resize(limite);
    }
    textos.insert(textos.begin(), texto);
    registro.GravarLista(NOME, textos);
    return textos;
}
