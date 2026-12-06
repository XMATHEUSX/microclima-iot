#!/usr/bin/env node
// Gera o par de chaves do Web Push. Cole as duas linhas no .env do servidor.
// Trocar as chaves depois cancela as inscrições dos celulares já cadastrados.
import webpush from 'web-push';
const { publicKey, privateKey } = webpush.generateVAPIDKeys();
console.log(`VAPID_PUBLIC=${publicKey}`);
console.log(`VAPID_PRIVATE=${privateKey}`);
