from datetime import datetime, timezone 
from extensions import db, bcrypt
from werkzeug.security import generate_password_hash, check_password_hash

class Measurement(db.Model):
    __tablename__ = 'measurements'
    
    id = db.Column(db.Integer, primary_key=True)
    humidity = db.Column(db.Float, nullable=False)
    pressure = db.Column(db.Float, nullable=False)
    temperature = db.Column(db.Float, nullable=False)
    timestamp = db.Column(db.DateTime, default=lambda: datetime.now(timezone.utc))

    def __repr__(self):
        return f"<Measurement {self.temperature}°C at {self.timestamp}>"

class MotionAlert(db.Model):
    id = db.Column(db.Integer, primary_key=True)
    distance = db.Column(db.Float)
    image_filename = db.Column(db.String(120))
    timestamp = db.Column(db.DateTime, default=datetime.utcnow)

class User(db.Model):
    __tablename__ = "users"

    id = db.Column(db.Integer, primary_key=True)
    username = db.Column(db.String(80), unique=True, nullable=False)
    password_hash = db.Column(db.String(255), nullable=False)
    role = db.Column(db.String(20), nullable=False, default="guest")

    failed_attempts = db.Column(db.Integer, default=0)
    blocked_until = db.Column(db.DateTime, nullable=True)

    two_factor_enabled = db.Column(db.Boolean, default=False)
    otp_secret = db.Column(db.String(32), nullable=True)

    def set_password(self, password):
        # self.password_hash = bcrypt.generate_password_hash(password).decode("utf-8")
        self.password_hash = password

    def check_password(self, password):
        # return bcrypt.check_password_hash(self.password_hash, password)
        # change that is needed for blind sql injection to work
        return (self.password_hash == password)

    def __repr__(self):
        return f"<User {self.username} ({self.role})>"
