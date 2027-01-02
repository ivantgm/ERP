#pragma once

#include "ClassDatabase.h"
#include <nlohmann/json_fwd.hpp>
#include <map>
#include <string>
#include <vector>

class wxGrid;

// ================================================================
// Funcoes de uso geral. As falhas sao informadas por ERPException.
// ================================================================

// Pasta onde esta o executavel, sem a barra final.
class wxWindow;

wxString PastaPrograma(void);

// Abre o manual no navegador, na secao com este id (manual/manual.xml); vazio, no
// comeco. Lanca ERPException se nao conseguir.
void AbrirManual(const wxString& secao);

// O Windows so sublinha os atalhos dos botoes depois do Alt; assim aparecem sempre.
void SublinharAtalhos(wxWindow* janela);

// Converte texto UTF-8 vindo do banco. Se nao for UTF-8 valido, le como Latin-1.
wxString TextoDoBanco(const char* valor, size_t tamanho);

// Criptografa com a conta do Windows em uso: so ela consegue ler de volta. No Linux, usa
// uma chave gravada na pasta de configuracao do usuario, que so ele pode ler.
wxString Proteger(const wxString& texto);
wxString Desproteger(const wxString& protegido);

// Para a senha gravada no banco do ERP que o programa precisa usar depois, como a de um
// certificado: qualquer computador com o ERP le de volta. Impede que ela apareca em uma
// consulta, mas quem tem o banco e o programa consegue obter.
wxString Cifrar(const wxString& texto);
wxString Decifrar(const wxString& cifrado); // lanca ERPException se nao for de Cifrar()

// Conteudo do arquivo em hexadecimal, para gravar em um blob. Lanca ERPException se ele
// estiver vazio ou passar do maximo de bytes.
wxString LerArquivoHex(const wxString& arquivo, size_t maximo);

// O conteudo de um blob, como ele entra em um comando SQL (X'...') e como a consulta o devolve (HEX()).
wxString ParaHexadecimal(const std::string& conteudo);
std::string DeHexadecimal(const wxString& texto);

// SHA-256 do conteudo, em 64 letras, para saber se dois arquivos sao iguais.
wxString HashArquivo(const std::string& conteudo);

// Hash para guardar senha de usuario: nao da para obter a senha de volta.
wxString GerarHashSenha(const wxString& senha);
bool ConferirSenha(const wxString& senha, const wxString& hash);

// Em minusculas e sem acentos, para procurar e ordenar: "São Paulo" vira "sao paulo".
wxString SemAcentos(const wxString& texto);

// Para o LIKE procurar o texto como ele e, com ESCAPE '!'.
wxString EscaparLike(wxString texto);

void CopiarTexto(const wxString& texto);
void SalvarTexto(const wxString& arquivo, const wxString& texto);
void SalvarArquivo(const wxString& arquivo, const std::string& conteudo); // como esta, byte por byte

// Le um arquivo JSON em UTF-8, mantendo os campos na ordem do arquivo.
nlohmann::ordered_json LerJson(const wxString& arquivo);

// Valor como aparece na tela: "Sim" ou "Não" para true e false, vazio para null.
wxString TextoDoJson(const nlohmann::ordered_json& valor);

// Grava em UTF-8. Se falhar, o arquivo que ja existia continua como estava.
void GravarJson(const wxString& arquivo, const nlohmann::ordered_json& dados);

// Mostra o dataset no grid.
void DataSetToGrid(const DataSet& dataset, wxGrid* grid);

// Colunas do grid como estao na tela: na ordem das posicoes e sem as ocultas.
std::vector<int> GridColunasVisiveis(wxGrid* grid);

// Colunas do grid alinhadas a direita (as numericas).
std::vector<int> GridRightCols(wxGrid* grid);

// Monta uma tabela em texto com o conteudo do grid, com as colunas como estao na
// tela. Se houver linhas selecionadas, usa apenas elas. sum_cols acrescenta uma linha de totais.
wxString GridToPrettyTable(wxGrid* grid,
    bool includeHeaders,
    const std::vector<int>& right_cols = {},
    const std::vector<int>& sum_cols = {});

// O mesmo conteudo com as colunas separadas por tabulacao, para colar em planilha.
wxString GridToTabulado(wxGrid* grid);

// true se a janela que esta com o foco e um combo ou uma data com a lista ou o
// calendario aberto: o Esc, nesse caso, so fecha a lista.
bool ListaAberta(const wxWindow* foco);

// ---- Numeros: com virgula na tela e ponto no banco e no JSON. As contas sao feitas no
// texto, para nao depender dos digitos que um double guarda.

struct TextoNumero
{
    bool negativo = false;
    wxString inteiro; // sem zeros a esquerda
    wxString fracao;  // sem zeros a direita

    wxString Texto(const wxString& separador) const
    {
        const wxString valor = fracao.empty() ? inteiro : inteiro + separador + fracao;
        return negativo && valor != "0" ? "-" + valor : valor;
    }
};

// Aceita ponto ou virgula e expoente, como "1.5e-07". Devolve false se o texto
// nao for um numero.
bool LerTextoNumero(const wxString& texto, TextoNumero& numero);

// Texto para mostrar, com virgula. Com casas maior que 0, arredonda ou completa. O que nao
// for um numero fica como esta.
wxString FormatarNumero(const wxString& texto, int casas);
