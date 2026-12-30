FROM python:3.12-slim
WORKDIR /app
COPY requirements.txt .
RUN python -m pip install --no-cache-dir --disable-pip-version-check --only-binary=:all: -r requirements.txt
COPY relay.py .
USER 65532:65532
EXPOSE 8765
CMD ["python", "-B", "relay.py", "--bind", "0.0.0.0"]
