FROM node:20-bookworm-slim
RUN apt-get update && apt-get install -y gcc libc6-dev && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY package*.json ./
RUN npm install --omit=dev
COPY . .
RUN gcc library_search.c -o library_search
CMD ["node", "server.js"]
