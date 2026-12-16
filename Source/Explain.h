#pragma once
#include <vector>
#include "Params.h"

// Explicacoes em linguagem simples (botao "?"). A ordem segue RGV::Mod.
namespace RGVExplain
{
    struct Sec { const char* head; const char* body; };
    struct Info { const char* title; std::vector<Sec> secs; };

    inline const Info& info (int mod)
    {
        static const std::vector<Info> all = {
          { "CLEAN · LIMPEZA", {
            { "O QUE É", "Uma faxina na gravação: tira o barulho de fundo e o “ronco” grave que o microfone pega sem querer." },
            { "COMPARAÇÃO", "É como fechar a janela de um quarto barulhento antes de gravar: a rua some e só sobra a sua voz." },
            { "PRA QUE SERVE", "Deixa a voz limpa. Quanto mais limpa a voz, melhor todos os outros efeitos funcionam." },
            { "QUANDO USAR", "Sempre no começo da cadeia, principalmente se você grava em casa." },
            { "CADA BOTÃO", "Hi-Pass: corta o grave abaixo desse ponto. Mais alto tira mais ronco, mas deixa a voz fininha.\nThresh: abaixo desse volume o som é tratado como barulho de fundo.\nReduce: quanto desse barulho é abafado." },
            { "CUIDADO", "Hi-Pass alto demais afina a voz. Thresh alto demais corta o começo e o fim das palavras." } } },
          { "EQ · EQUALIZADOR", {
            { "O QUE É", "Controla quanto de grave, médio e agudo a sua voz tem." },
            { "COMPARAÇÃO", "É o botão de grave e agudo do som do carro, só que bem mais preciso." },
            { "PRA QUE SERVE", "Tira o som abafado ou “de caixa”, dá brilho e deixa a voz clara por cima do beat." },
            { "QUANDO USAR", "Depois da limpeza. Primeiro corte o que incomoda, depois reforce o que você gosta." },
            { "CADA BOTÃO", "Low: o grave (o corpo da voz).\nFreq: escolhe uma região do médio.\nGain: quanto essa região sobe ou desce.\nQ: o quão estreito é o ajuste.\nHigh: o agudo (o brilho)." },
            { "CUIDADO", "Agudo demais cansa o ouvido. Grave demais deixa a voz embolada." } } },
          { "COMP · COMPRESSOR", {
            { "O QUE É", "Controla o volume da voz sozinho: abaixa o que está alto demais." },
            { "COMPARAÇÃO", "Imagine um amigo com a mão no volume do rádio: quando você grita ele abaixa um pouco, e depois sobe tudo junto." },
            { "PRA QUE SERVE", "A voz fica firme e presente, sem sumir nos sussurros nem estourar nos gritos." },
            { "QUANDO USAR", "Depois do EQ de limpeza." },
            { "CADA BOTÃO", "Thresh: a partir de quão alto ele começa a agir.\nRatio: a força. Mais alto, mais ele segura.\nAttack: quão rápido ele reage.\nRelease: quão rápido ele solta.\nGain: volume extra no final." },
            { "CUIDADO", "Comprimir demais tira a vida e a emoção da voz." } } },
          { "DE-ESS · ANTI-CHIADO", {
            { "O QUE É", "Acalma o chiado do “S”, do “X” e do “CH”." },
            { "COMPARAÇÃO", "Imagine que sua voz é uma estrada e os sons de S são carros passando rápido demais. O de-esser é o radar que segura a velocidade." },
            { "PRA QUE SERVE", "Deixa a voz confortável de ouvir, sem apagar a pronúncia." },
            { "QUANDO USAR", "Depois do compressor, que costuma deixar os S mais fortes." },
            { "CADA BOTÃO", "Freq: onde está o chiado da sua voz (normalmente entre 5 e 9 kHz).\nThresh: a partir de quão forte o S é segurado.\nAmount: o quanto ele segura." },
            { "CUIDADO", "Demais, a pessoa parece falar com a língua presa." } } },
          { "SATURATE · SATURAÇÃO", {
            { "O QUE É", "Dá aquela “sujeirinha” boa: a voz fica mais quente, forte e agressiva." },
            { "COMPARAÇÃO", "É um amplificador de guitarra um pouco forçado: quando o som aperta demais, ele fica mais grosso." },
            { "PRA QUE SERVE", "Faz a voz aparecer mais na música, mesmo em volume baixo." },
            { "QUANDO USAR", "Em vozes agressivas, ad-libs e refrões." },
            { "CADA BOTÃO", "Drive: o quanto você força. Mais alto, mais sujo.\nTone: corta o brilho da sujeira.\nMix: quanto do som sujo entra na mistura." },
            { "CUIDADO", "Drive demais deixa a voz esturricada e cansativa." } } },
          { "DOUBLER · VOZ DOBRADA", {
            { "O QUE É", "Cria uma cópia da voz, um pouquinho diferente, e toca junto com ela." },
            { "COMPARAÇÃO", "É como duas pessoas cantando a mesma frase juntas: nunca saem 100% iguais, e é isso que dá corpo." },
            { "PRA QUE SERVE", "Deixa a voz mais grossa, larga e épica." },
            { "QUANDO USAR", "Refrões e frases de impacto. Nos versos, só um pouquinho." },
            { "CADA BOTÃO", "Detune: o quanto a cópia desafina.\nWidth: o quão aberta ela fica pros lados.\nMix: volume da cópia." },
            { "CUIDADO", "Detune demais soa desafinado." } } },
          { "DELAY · ECO", {
            { "O QUE É", "Repete a voz como um eco, cada vez mais baixinho." },
            { "COMPARAÇÃO", "Grite dentro de um vale: você ouve a sua voz voltando de novo e de novo, até sumir." },
            { "PRA QUE SERVE", "Dá espaço e destaque ao fim das frases." },
            { "QUANDO USAR", "No fim das frases e nos ad-libs. Evite deixar o eco bater no meio das palavras." },
            { "CADA BOTÃO", "Time: o tempo entre um eco e outro.\nFeedback: quantas vezes o eco repete.\nMix: o volume dos ecos." },
            { "CUIDADO", "Eco demais embola a letra." } } },
          { "REVERB · SALA", {
            { "O QUE É", "Faz a sua voz parecer gravada dentro de um lugar: banheiro, igreja ou estádio." },
            { "COMPARAÇÃO", "Grite “oi” num banheiro: o som bate nas paredes e volta. O reverb inventa essas paredes dentro do computador." },
            { "PRA QUE SERVE", "Cola a voz na música e dá clima. Sem reverb, a voz fica “seca”, como se estivesse colada por cima do beat." },
            { "QUANDO USAR", "Pouco nos versos, pra não embolar. Mais no fim das frases e nos ad-libs." },
            { "CADA BOTÃO", "Size: sala maior, eco mais longo.\nDamp: mais alto, som mais escuro e macio.\nMix: quanto da sala você ouve." },
            { "CUIDADO", "Reverb demais deixa a voz longe e embolada." } } },
          { "LIMITER · TETO", {
            { "O QUE É", "Uma parede de segurança no final: o volume nunca passa dela." },
            { "COMPARAÇÃO", "É o teto de um quarto: por mais que você pule, não passa dele." },
            { "PRA QUE SERVE", "Evita estouro e distorção ruim, e deixa a voz mais forte no geral." },
            { "QUANDO USAR", "Sempre por último na cadeia." },
            { "CADA BOTÃO", "Ceiling: a altura do teto.\nGain: quanto você empurra a voz contra o teto.\nRelease: quão rápido ele solta depois de segurar." },
            { "CUIDADO", "Empurrar demais deixa tudo “espremido”." } } }
        };
        return all[(size_t) mod];
    }
}
