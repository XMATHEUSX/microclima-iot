# Backend + PWA do Microclima. Um único processo Node, sem etapa de build.
FROM node:22-alpine
ENV NODE_ENV=production
WORKDIR /app
COPY package.json package-lock.json ./
RUN npm ci --omit=dev && npm cache clean --force
COPY src ./src
COPY public ./public
COPY scripts ./scripts
# /dados guarda só as inscrições de notificação (volume do compose).
RUN mkdir -p /dados && chown node:node /dados
USER node
EXPOSE 8080
HEALTHCHECK --interval=30s --timeout=5s --retries=3 \
  CMD wget -qO- http://127.0.0.1:8080/api/saude >/dev/null || exit 1
CMD ["node", "src/servidor.js"]
