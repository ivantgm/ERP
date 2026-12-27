#pragma once

#include <wx/wx.h> // antes do json, porque configura os avisos do CRT
#include <nlohmann/json.hpp>
#include <functional>
#include <string>

// ---- Atributos de um no da estrutura (ver ClassEstrutura). Sem ela, o no e null e valem os padroes.

const nlohmann::ordered_json& Atributo(const nlohmann::ordered_json& no, const char* nome); // null se nao houver
wxString TextoDoAtributo(const nlohmann::ordered_json& no, const char* nome);
int TamanhoDoAtributo(const nlohmann::ordered_json& no, const char* nome); // 0 se nao houver
bool Marcado(const nlohmann::ordered_json& no, const char* nome);
const nlohmann::ordered_json& NoDoCampo(const nlohmann::ordered_json& no, const std::string& chave);
// O caption ou, sem ele, o prefixo e a chave.
wxString NomeDoCampo(const nlohmann::ordered_json& no, const std::string& chave, const wxString& prefixo);

// O que ha em comum entre todos os controles que o PanelJson cria para os campos. Cada um
// herda do controle do wxWidgets e desta classe:
//
//   class TextCtrl : public wxTextCtrl, public JSONCtrl
//
// O PanelJson so usa os campos por aqui: um tipo de campo novo e uma classe nova, criada em
// JSONCtrlFactory. Nenhum campo usa a classe do wxWidgets diretamente, mesmo que a
// nossa nao acrescente nada.
class JSONCtrl
{
public:
    // ordered_json mantem os campos na ordem do arquivo.
    using Json = nlohmann::ordered_json;

    // Campo da estrutura que o controle mostra. O no precisa durar mais que o controle.
    struct Campo
    {
        const Json* no;
        wxString nome; // para o rotulo e as mensagens
    };

    virtual ~JSONCtrl(void) = default;

    virtual wxWindow* Janela(void) = 0; // o proprio controle
    const Json& No(void) const { return *campo.no; }
    const wxString& Nome(void) const { return campo.nome; }

    // Espaco que o campo pede no formulario, em caracteres.
    virtual int Largura(void) const = 0;
    // false: o controle ja mostra o nome do campo, e nao estica.
    virtual bool ComRotulo(void) const { return true; }
    // false: fica do tamanho dele, sem crescer para ocupar a linha.
    virtual bool Estica(void) const { return true; }
    // Os que nao esticam, de numero e de data, tem todos a mesma largura, para esta quantidade
    // de numeros, que sao LARGURA_FIXA caracteres comuns.
    static const int DIGITOS = 20;
    static const int LARGURA_FIXA = 16;

    // Valor do que esta na tela; o que nao mudou volta exatamente como estava nos dados.
    // Lanca ERPException se for invalido.
    Json LerValor(void) const;
    // Os dados passaram a ter este valor, que ja esta na tela. Acerta o formato.
    void Confirmar(const Json& valor);
    // Mostra outro valor, sem ser a pessoa quem digitou. Nem todos os tipos aceitam.
    virtual void Preencher(const Json&) {}
    virtual void Limpar(void) = 0;

    // O que esta na tela, para saber se mudou.
    virtual wxString Texto(void) const { return wxEmptyString; }
    virtual bool Mudou(void) const { return Texto() != inicial; }
    virtual bool Vazio(void) const { return Texto().Strip(wxString::both).empty(); }

    // Lanca ERPException se o que foi digitado nao servir.
    virtual void Conferir(void) const {}
    // true: confere tambem quando a pessoa vai para outro campo, e nao so ao gravar.
    virtual bool ConfereAoSair(void) const { return false; }
    // Termina o que a pessoa comecou no campo, antes de LerValor(). Lanca ERPException.
    virtual void Resolver(void) {}

    // Leva o foco ao campo e, se for de digitar, seleciona o texto.
    virtual void Focar(void) { Janela()->SetFocus(); }
    // Texto apagado que aparece enquanto o campo esta vazio. So nos de texto.
    virtual void SetTextoVazio(const wxString&) {}

    // Busca o conteudo de um arquivo que ainda esta no banco (ver ArquivoBanco), em hexadecimal.
    using FuncaoLerArquivo = std::function<wxString(const wxString& endereco)>;
    virtual void SetLerArquivo(const FuncaoLerArquivo&) {} // so nos que mostram o conteudo

    // Se a estrutura deixa editar este campo.
    bool Editavel(void) const;
    void Bloquear(void) { bloqueado = true; }
    virtual void PermitirEdicao(bool permitir) { Janela()->Enable(permitir); }

    // Chamada quando a pessoa muda o campo.
    std::function<void(void)> ao_alterar;

    // O caption da opcao com este valor, ou o proprio valor.
    static wxString CaptionDaOpcao(const Json& valor, const Json& no);

protected:
    JSONCtrl(void); // controle usado dentro de outro, que nao e um campo
    JSONCtrl(const Campo& campo, const Json& valor) : campo(campo), gravado(valor) {}

    const Json& Gravado(void) const { return gravado; } // o valor nos dados
    virtual Json Ler(void) const = 0;                   // o valor da tela, quando mudou
    virtual void Formatar(void) {}
    virtual bool Requerido(void) const { return Marcado(No(), "requerido"); }

    void Alterou(void);
    void ConferirTamanho(const wxString& texto) const; // tamanho_minimo e tamanho_maximo
    Json SemValor(void) const { return gravado.is_string() ? Json("") : Json(); }
    // As opcoes que podem ser escolhidas, das listas. "valor" e o atual.
    Json Opcoes(const wxString& valor) const;
    // Guarda o texto com o mesmo tipo que o campo ja tem nos dados.
    Json ComoNosDados(const wxString& texto) const;

private:
    Campo campo;
    Json gravado;
    wxString inicial; // Texto() quando a tela tem o valor gravado
    bool bloqueado = false;
};
