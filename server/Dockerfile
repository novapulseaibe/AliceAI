FROM python:3.12-slim
WORKDIR /app
COPY requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt
COPY transcribe_service.py .
EXPOSE 8080
CMD ["uvicorn", "transcribe_service:app", "--host", "0.0.0.0", "--port", "8080"]
