FROM python:3.13.7-alpine3.22

RUN pip install --no-cache-dir pyftpdlib==2.2.0

COPY ftpserver.py /app/ftpserver.py

USER nobody
WORKDIR /app
ENV PYTHONUNBUFFERED=1 \
    FTP_ROOT=/programs \
    FTP_HOST=0.0.0.0 \
    FTP_PORT=2121

EXPOSE 2121 30000-30009
CMD ["python", "/app/ftpserver.py"]
